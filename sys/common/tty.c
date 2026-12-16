#include <sys/tty.h>
#include <sys/proc.h>
#include <signal.h>
#include <sys/ttydev.h>
#include <sys/termios.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/ioctl.h>
#include <sys/fcntl.h>
#include <sys/unistd.h>
#include <sys/sched.h>
#include <sys/time.h>

#include <string.h>

static int ttyq_put(struct tty_queue* q, unsigned char data) {
	if(q->count >= TTYQ_SIZE) return 0;

	q->data[q->tail] = data;
	q->tail		 = (q->tail + 1) % TTYQ_SIZE;
	q->count++;

	return 1;
}

static int ttyq_get(struct tty_queue* q, unsigned char* data) {
	if(q->count == 0) return 0;

	*data	= q->data[q->head];
	q->head = (q->head + 1) % TTYQ_SIZE;
	q->count--;

	return 1;
}

static int ttyq_peek(struct tty_queue* q, unsigned char* data) {
	if(q->count == 0) return 0;

	*data = q->data[q->head];

	return 1;
}

static int ttyq_unput(struct tty_queue* q) {
	if(q->count == 0) return 0;

	q->tail = (q->tail + TTYQ_SIZE - 1) % TTYQ_SIZE;
	q->count--;

	return 1;
}

static void ttyq_clear(struct tty_queue* q) {
	q->head	 = 0;
	q->tail	 = 0;
	q->count = 0;
}

static unsigned int ttyq_space(struct tty_queue* q) {
	return TTYQ_SIZE - q->count;
}

static int ttyrec_put(struct tty_canrec_queue* q, unsigned int length) {
	if(q->count >= TTYQ_SIZE) return 0;

	q->data[q->tail] = length;
	q->tail		 = (q->tail + 1) % TTYQ_SIZE;
	q->count++;

	return 1;
}

static void ttyrec_consume(struct tty_canrec_queue* q) {
	if(q->count == 0) return;

	if(--q->data[q->head] == 0) {
		q->head = (q->head + 1) % TTYQ_SIZE;
		q->count--;
	}
}

static void ttyrec_discard(struct tty_canrec_queue* q) {
	if(q->count == 0) return;

	q->head = (q->head + 1) % TTYQ_SIZE;
	q->count--;
}

static int tty_commit_raw(struct tty* tty, int eof) {
	unsigned int  length;
	unsigned char c;

	length = tty->rawq.count;

	if(length == 0) {
		if(eof) return ttyrec_put(&tty->canrecq, 0);
		return 0;
	}

	if(ttyq_space(&tty->canq) < length || tty->canrecq.count >= TTYQ_SIZE) {
		return 0;
	}

	while(ttyq_get(&tty->rawq, &c)) ttyq_put(&tty->canq, c);

	ttyrec_put(&tty->canrecq, length);
	return 1;
}

void tty_init(struct tty* tty, const struct tty_ops* ops) {
	memset(tty, 0, sizeof(*tty));

	spinlock_init(&tty->lock);

	waiter_init(&tty->rwait);
	waiter_init(&tty->wwait);

	mutex_init(&tty->read_mutex);
	mutex_init(&tty->write_mutex);
	mutex_init(&tty->param_mutex);

	tty->ops = ops;

	tty_defaults(tty);
}

void tty_defaults(struct tty* tty) {
	memset(&tty->termios, 0, sizeof(tty->termios));

	tty->termios.c_iflag = ICRNL;
	tty->termios.c_oflag = OPOST | ONLCR;
	tty->termios.c_cflag = CREAD | CS8;
	tty->termios.c_lflag = ICANON | ECHO | ECHOE | ISIG;

	tty->termios.c_cc[VINTR]  = 0x03;
	tty->termios.c_cc[VQUIT]  = 0x1c;
	tty->termios.c_cc[VSUSP]  = 0x1a;
	tty->termios.c_cc[VERASE] = 0x7f;
	tty->termios.c_cc[VKILL]  = 0x15;
	tty->termios.c_cc[VEOF]	  = 0x04;
	tty->termios.c_cc[VSTART] = 0x11;
	tty->termios.c_cc[VSTOP]  = 0x13;
	tty->termios.c_cc[VMIN]	  = 1;
	tty->termios.c_cc[VTIME]  = 0;
}

int tty_open(struct tty* tty, int flags, int mode) {
	intr_flags_t irq;
	proc_t*	     proc;

	irq = spinlock_lock_irqsave(&tty->lock);

	if(tty->open_count == 0) tty->state |= TS_ISOPEN;

	tty->open_count++;
	proc = proc_current();

	if(tty->t_pgrp == 0 && proc != NULL) tty->t_pgrp = proc->pgid;

	spinlock_unlock_irqrestore(&tty->lock, irq);

	return 0;
}

int tty_close(struct tty* tty) {
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&tty->lock);

	if(tty->open_count != 0) {
		tty->open_count--;

		if(tty->open_count == 0) {
			tty->state &= ~TS_ISOPEN;
			tty->t_pgrp = 0;
		}
	}

	spinlock_unlock_irqrestore(&tty->lock, irq);

	if(tty->ops != NULL && tty->ops->close != NULL) tty->ops->close(tty);

	return 0;
}

void tty_pkt_notify(struct tty* tty, int flags) {
	if(tty->pktmode && tty->ops != NULL && tty->ops->pkt_notify != NULL) tty->ops->pkt_notify(tty, flags);
}

static int tty_background(struct tty* tty, int sig) {
	proc_t*	     proc = proc_current();
	intr_flags_t irq;
	pid_t	     pgrp;

	if(proc == NULL) return 0;

	irq  = spinlock_lock_irqsave(&tty->lock);
	pgrp = tty->t_pgrp;
	spinlock_unlock_irqrestore(&tty->lock, irq);

	if(pgrp == 0 || proc->pgid == pgrp) return 0;

	if(proc->sighand[sig] == SIG_IGN || (proc->sig_mask & (1U << sig))) return -1;

	proc_post_signal(proc, sig);

	return 1;
}

int tty_read(struct tty* tty, struct uio* uio, int flags) {
	intr_flags_t	  irq;
	struct tty_queue* q;
	unsigned char	  c;
	size_t		  initial, limit, minimum;
	unsigned int	  record_length;
	unsigned long	  deadline;
	int		  st, canonical, vmin, vtime;
	int		  bg, timed;

	bg = tty_background(tty, SIGTTIN);
	if(bg > 0) return EINTR;
	if(bg < 0) return EIO;

	st	= 0;
	timed	= 0;
	initial = uio->uio_resid;

	mutex_lock(&tty->read_mutex);

	while(uio->uio_resid != 0) {
		irq = spinlock_lock_irqsave(&tty->lock);

		canonical = (tty->termios.c_lflag & ICANON) != 0;

		if(canonical) {
			q	= &tty->canq;
			minimum = 0;
		} else {
			q = &tty->rawq;

			vmin  = tty->termios.c_cc[VMIN];
			vtime = tty->termios.c_cc[VTIME];

			minimum = (size_t)vmin;
			if(minimum > uio->uio_resid) minimum = uio->uio_resid;
		}

		while(canonical ? tty->canrecq.count == 0 : q->count < minimum || (minimum == 0 && vtime != 0 && q->count == 0)) {
			if(tty->state & TS_HANGUP) {
				spinlock_unlock_irqrestore(&tty->lock, irq);
				goto done;
			}

			if((flags & O_NONBLOCK) && (canonical ? tty->canrecq.count == 0 : q->count == 0)) {
				spinlock_unlock_irqrestore(&tty->lock, irq);
				st = EWOULDBLOCK;
				goto done;
			}

			if((flags & O_NONBLOCK) || (!canonical && minimum == 0 && vtime == 0)) break;

			timed = !canonical && vtime != 0 && (vmin == 0 || q->count != 0 || uio->uio_resid != initial);

			if(timed) {
				deadline = ticks + ticktime((unsigned int)vtime * 100);
				sched_timeout_arm(deadline);
			}

			waiter_sleep(&tty->rwait, &tty->lock, irq);

			if(timed) {
				sched_timeout_disarm();
				waiter_unsleep(&tty->rwait);
			}

			if(signal_pending_eintr(proc_current())) {
				spinlock_unlock_irqrestore(&tty->lock, irq);
				st = EINTR;
				goto done;
			}

			canonical = (tty->termios.c_lflag & ICANON) != 0;
			q	  = canonical ? &tty->canq : &tty->rawq;

			if(!canonical) {
				vmin  = tty->termios.c_cc[VMIN];
				vtime = tty->termios.c_cc[VTIME];

				minimum = (size_t)vmin;
				if(minimum > uio->uio_resid) minimum = uio->uio_resid;
			} else {
				minimum = 0;
			}

			/* VTIME expired */
			if(timed && (long)(ticks - deadline) >= 0 && q->count < (minimum != 0 ? minimum : 1)) break;
		}

		if(canonical) {
			record_length = tty->canrecq.data[tty->canrecq.head];

			if(record_length == 0) {
				ttyrec_discard(&tty->canrecq);
				spinlock_unlock_irqrestore(&tty->lock, irq);
				break;
			}

			limit = (size_t)record_length;
		} else {
			limit = q->count;
		}

		if(limit > uio->uio_resid) limit = uio->uio_resid;

		spinlock_unlock_irqrestore(&tty->lock, irq);

		while(limit != 0 && uio->uio_resid != 0) {
			irq = spinlock_lock_irqsave(&tty->lock);

			if(!ttyq_peek(q, &c)) {
				spinlock_unlock_irqrestore(&tty->lock, irq);
				break;
			}

			spinlock_unlock_irqrestore(&tty->lock, irq);

			st = uiomove(&c, 1, uio);
			if(st != 0) goto done;

			irq = spinlock_lock_irqsave(&tty->lock);

			if(ttyq_get(q, &c) && canonical) ttyrec_consume(&tty->canrecq);

			spinlock_unlock_irqrestore(&tty->lock, irq);

			limit--;
		}

		if(canonical) break;

		break;
	}

done:
	mutex_unlock(&tty->read_mutex);

	if(st != 0 && initial != uio->uio_resid) st = 0;

	return st;
}

int tty_write(struct tty* tty, struct uio* uio, int flags) {
	intr_flags_t  irq;
	unsigned char c;
	unsigned int  oflag;
	unsigned int  lflag;
	size_t	      initial;
	int	      st;
	int	      bg;

	irq   = spinlock_lock_irqsave(&tty->lock);
	oflag = tty->termios.c_oflag;
	lflag = tty->termios.c_lflag;
	spinlock_unlock_irqrestore(&tty->lock, irq);

	if(lflag & TOSTOP) {
		bg = tty_background(tty, SIGTTOU);
		if(bg > 0) return EINTR;
	}

	irq = spinlock_lock_irqsave(&tty->lock);
	if(tty->state & TS_HANGUP) {
		spinlock_unlock_irqrestore(&tty->lock, irq);
		return EIO;
	}
	spinlock_unlock_irqrestore(&tty->lock, irq);

	st	= 0;
	initial = uio->uio_resid;

	mutex_lock(&tty->write_mutex);

	while(uio->uio_resid != 0) {
		irq = spinlock_lock_irqsave(&tty->lock);

		while(ttyq_space(&tty->outq) < tty->out_reserved + 2) {
			if(flags & O_NONBLOCK) {
				spinlock_unlock_irqrestore(&tty->lock, irq);
				st = EWOULDBLOCK;
				goto done;
			}

			waiter_sleep(&tty->wwait, &tty->lock, irq);
		}

		tty->out_reserved += 2;

		spinlock_unlock_irqrestore(&tty->lock, irq);

		st = uiomove(&c, 1, uio);

		irq = spinlock_lock_irqsave(&tty->lock);

		tty->out_reserved -= 2;

		if(st == 0) {
			oflag = tty->termios.c_oflag;

			if((oflag & OPOST) && (oflag & ONLCR) && c == '\n') {
				ttyq_put(&tty->outq, '\r');
				ttyq_put(&tty->outq, '\n');
			} else {
				ttyq_put(&tty->outq, c);
			}
		}

		spinlock_unlock_irqrestore(&tty->lock, irq);

		if(st != 0) break;

		tty_start(tty);
	}

done:
	mutex_unlock(&tty->write_mutex);

	if(st != 0 && initial != uio->uio_resid) st = 0;

	return st;
}

int tty_poll(struct tty* tty, int events) {
	intr_flags_t irq;
	int	     ready;

	ready = 0;

	irq = spinlock_lock_irqsave(&tty->lock);

	if(events & SEL_READ) {
		if(tty->state & TS_HANGUP) ready |= SEL_READ;

		if(tty->termios.c_lflag & ICANON) {
			if(tty->canrecq.count != 0) ready |= SEL_READ;
		} else {
			int vmin = tty->termios.c_cc[VMIN];

			if(vmin == 0 || tty->rawq.count >= (unsigned int)vmin) ready |= SEL_READ;
		}
	}

	if(events & SEL_WRITE) {
		if(ttyq_space(&tty->outq) >= tty->out_reserved + 2) ready |= SEL_WRITE;
	}

	spinlock_unlock_irqrestore(&tty->lock, irq);

	return ready;
}

int tty_fionread(struct tty* tty) {
	intr_flags_t irq;
	int	     count;

	irq = spinlock_lock_irqsave(&tty->lock);

	count = (int)((tty->termios.c_lflag & ICANON) ? tty->canq.count : tty->rawq.count);

	spinlock_unlock_irqrestore(&tty->lock, irq);

	return count;
}

static void tty_drain(struct tty* tty) {
	intr_flags_t irq;

	mutex_lock(&tty->write_mutex);

	irq = spinlock_lock_irqsave(&tty->lock);

	while(tty->outq.count != 0) waiter_sleep(&tty->wwait, &tty->lock, irq);

	spinlock_unlock_irqrestore(&tty->lock, irq);

	mutex_unlock(&tty->write_mutex);
}

int tty_ioctl(struct tty* tty, unsigned long cmd, void* data, int flags) {
	intr_flags_t irq;

	switch(cmd) {
	case TIOCGETA:
		irq		       = spinlock_lock_irqsave(&tty->lock);
		*(struct termios*)data = tty->termios;
		spinlock_unlock_irqrestore(&tty->lock, irq);
		return 0;

	case TIOCSETA:
		return tty_param(tty, (const struct termios*)data);

	case TIOCSETAW:
		tty_drain(tty);
		return tty_param(tty, (const struct termios*)data);

	case TIOCSETAF:
		tty_flush(tty, TTY_FLUSH_INPUT);
		return tty_param(tty, (const struct termios*)data);

	case TIOCGWINSZ:
	{
		struct winsize* ws = data;

		irq	   = spinlock_lock_irqsave(&tty->lock);
		ws->ws_row = tty->ws_row;
		ws->ws_col = tty->ws_col;
		spinlock_unlock_irqrestore(&tty->lock, irq);
		ws->ws_xpixel = 0;
		ws->ws_ypixel = 0;
		return 0;
	}

	case TIOCSWINSZ:
	{
		struct winsize* ws = data;
		pid_t		pgrp;
		int		changed;

		irq	    = spinlock_lock_irqsave(&tty->lock);
		changed	    = tty->ws_row != ws->ws_row || tty->ws_col != ws->ws_col;
		tty->ws_row = ws->ws_row;
		tty->ws_col = ws->ws_col;
		pgrp	    = tty->t_pgrp;
		spinlock_unlock_irqrestore(&tty->lock, irq);
		if(changed && pgrp != 0) proc_post_signal_group(pgrp, SIGWINCH);
		return 0;
	}

	case TIOCGETD:
		*(int*)data = TTYDISC;
		return 0;

	case TIOCSETD:
		return *(int*)data == TTYDISC ? 0 : EINVAL;

	case TIOCSPGRP:
		if(*(pid_t*)data <= 0) return EINVAL;

		irq	    = spinlock_lock_irqsave(&tty->lock);
		tty->t_pgrp = *(pid_t*)data;
		spinlock_unlock_irqrestore(&tty->lock, irq);
		return 0;

	case TIOCGPGRP:
		irq	      = spinlock_lock_irqsave(&tty->lock);
		*(pid_t*)data = tty->t_pgrp;
		spinlock_unlock_irqrestore(&tty->lock, irq);
		return 0;

	case TIOCSCTTY:
	{
		proc_t* proc = proc_current();

		if(proc == NULL) return ENXIO;
		if(proc->ctty == tty->dev && proc->ctty_acquired) return 0;
		if(proc->sid != proc->pid) return EPERM;
		if(proc->ctty_acquired) return EPERM;
		if(proc_ctty_held(tty->dev, proc)) return EPERM;

		proc->ctty	    = tty->dev;
		proc->ctty_acquired = 1;

		irq	    = spinlock_lock_irqsave(&tty->lock);
		tty->t_pgrp = proc->pgid;
		spinlock_unlock_irqrestore(&tty->lock, irq);

		return 0;
	}

	case TIOCNOTTY:
	{
		proc_t* proc = proc_current();

		if(proc == NULL) return ENXIO;
		if(proc->ctty != tty->dev) return ENOTTY;

		proc->ctty	    = DEVICE_ERROR;
		proc->ctty_acquired = 0;

		return 0;
	}

	case TIOCFLUSH:
	{
		int rw	  = *(int*)data;
		int flush = 0;

		if(rw == 0 || (rw & FREAD)) flush |= TTY_FLUSH_INPUT;
		if(rw == 0 || (rw & FWRITE)) flush |= TTY_FLUSH_OUTPUT;

		tty_flush(tty, flush);

		return 0;
	}

	case TIOCSTOP:
		irq = spinlock_lock_irqsave(&tty->lock);
		tty->state |= TS_TTSTOP;
		spinlock_unlock_irqrestore(&tty->lock, irq);
		tty_pkt_notify(tty, TIOCPKT_STOP);
		return 0;

	case TIOCSTART:
		irq = spinlock_lock_irqsave(&tty->lock);
		tty->state &= ~TS_TTSTOP;
		spinlock_unlock_irqrestore(&tty->lock, irq);
		tty_pkt_notify(tty, TIOCPKT_START);
		tty_start(tty);
		return 0;

	case TIOCSTI:
	{
		proc_t* proc = proc_current();

		if(proc == NULL) return ENXIO;
		if(proc->ctty != tty->dev && proc->euid != 0) return EPERM;

		tty_input(tty, *(unsigned char*)data, 0);

		return 0;
	}
	}

	return ENOTTY;
}

void tty_start(struct tty* tty) {
	intr_flags_t	      irq;
	const struct tty_ops* ops;
	int		      start;

	irq = spinlock_lock_irqsave(&tty->lock);

	start = (tty->outq.count != 0) && !(tty->state & TS_TTSTOP);

	ops = tty->ops;

	spinlock_unlock_irqrestore(&tty->lock, irq);

	if(start && ops != NULL && ops->start != NULL) ops->start(tty);
}

static int tty_echo_locked(struct tty* tty, unsigned char c) {
	unsigned int oflag;

	oflag = tty->termios.c_oflag;

	if((oflag & OPOST) && (oflag & ONLCR) && c == '\n') {
		if(ttyq_space(&tty->outq) <= tty->out_reserved + 1) return 0;

		ttyq_put(&tty->outq, '\r');
	} else if(ttyq_space(&tty->outq) <= tty->out_reserved) {
		return 0;
	}

	return ttyq_put(&tty->outq, c);
}

void tty_input(struct tty* tty, unsigned char data, unsigned int flags) {
	intr_flags_t  irq;
	unsigned int  iflag, lflag;
	unsigned char c;
	int	      wakeup, start, canonical, delimiter;

	c      = data;
	wakeup = 0;
	start  = 0;

	irq = spinlock_lock_irqsave(&tty->lock);

	iflag	  = tty->termios.c_iflag;
	lflag	  = tty->termios.c_lflag;
	canonical = (lflag & ICANON) != 0;

	if(c == '\r') {
		if(iflag & IGNCR) {
			spinlock_unlock_irqrestore(&tty->lock, irq);
			return;
		}

		if(iflag & ICRNL) c = '\n';
	} else if(c == '\n' && (iflag & INLCR)) {
		c = '\r';
	}

	if(lflag & ISIG) {
		int sig;

		sig = 0;

		if(c == tty->termios.c_cc[VINTR] && tty->termios.c_cc[VINTR] != _POSIX_VDISABLE) {
			sig = SIGINT;
		} else if(c == tty->termios.c_cc[VQUIT] && tty->termios.c_cc[VQUIT] != _POSIX_VDISABLE) {
			sig = SIGQUIT;
		} else if(c == tty->termios.c_cc[VSUSP] && tty->termios.c_cc[VSUSP] != _POSIX_VDISABLE) {
			sig = SIGTSTP;
		}

		if(sig != 0) {
			thread_t* reader;
			proc_t*	  target;
			pid_t	  pgrp;

			reader = tty->rwait.head;
			target = reader != NULL ? reader->proc : NULL;
			pgrp   = tty->t_pgrp;

			spinlock_unlock_irqrestore(&tty->lock, irq);

			if(pgrp != 0) {
				proc_post_signal_group(pgrp, sig);
			} else if(target != NULL) {
				proc_post_signal(target, sig);
			}

			tty_flush(tty, TTY_FLUSH_INPUT);
			return;
		}
	}

	if(iflag & IXON) {
		if(c == tty->termios.c_cc[VSTOP] && tty->termios.c_cc[VSTOP] != _POSIX_VDISABLE) {
			tty->state |= TS_TTSTOP;
			spinlock_unlock_irqrestore(&tty->lock, irq);
			tty_pkt_notify(tty, TIOCPKT_STOP);
			return;
		}

		if(c == tty->termios.c_cc[VSTART] && tty->termios.c_cc[VSTART] != _POSIX_VDISABLE) {
			tty->state &= ~TS_TTSTOP;
			start = 1;
			spinlock_unlock_irqrestore(&tty->lock, irq);
			tty_pkt_notify(tty, TIOCPKT_START);

			if(start) tty_start(tty);
			return;
		}
	}

	if(canonical && c == tty->termios.c_cc[VEOF] && tty->termios.c_cc[VEOF] != _POSIX_VDISABLE) {
		wakeup = tty_commit_raw(tty, 1);
		spinlock_unlock_irqrestore(&tty->lock, irq);

		if(wakeup) {
			waiter_wakeup(&tty->rwait);
			selwakeup(&tty->sel_read);
		}
		return;
	}

	if(canonical) {
		if(c == tty->termios.c_cc[VERASE] && tty->termios.c_cc[VERASE] != _POSIX_VDISABLE) {
			if(ttyq_unput(&tty->rawq) && (lflag & ECHO) && (lflag & ECHOE)) {
				tty_echo_locked(tty, '\b');
				tty_echo_locked(tty, ' ');
				tty_echo_locked(tty, '\b');
				start = 1;
			}

			spinlock_unlock_irqrestore(&tty->lock, irq);

			if(start) tty_start(tty);
			return;
		}

		if(c == tty->termios.c_cc[VKILL] && tty->termios.c_cc[VKILL] != _POSIX_VDISABLE) {
			ttyq_clear(&tty->rawq);

			if((lflag & ECHO) && (lflag & ECHOK)) {
				tty_echo_locked(tty, '\n');
				start = 1;
			}

			spinlock_unlock_irqrestore(&tty->lock, irq);

			if(start) tty_start(tty);
			return;
		}
	}

	if(!ttyq_put(&tty->rawq, c)) {
		spinlock_unlock_irqrestore(&tty->lock, irq);
		return;
	}

	delimiter = c == '\n';

	if(canonical && delimiter) {
		wakeup = tty_commit_raw(tty, 0);
	} else if(!canonical) {
		wakeup = 1;
	}

	if(lflag & ECHO) {
		if(tty_echo_locked(tty, c)) start = 1;
	}

	spinlock_unlock_irqrestore(&tty->lock, irq);

	if(wakeup) {
		waiter_wakeup(&tty->rwait);
		selwakeup(&tty->sel_read);
	}

	if(start) tty_start(tty);
}

int tty_output_getc(struct tty* tty, unsigned char* data) {
	intr_flags_t irq;
	int	     result;

	irq = spinlock_lock_irqsave(&tty->lock);

	if((tty->state & TS_TTSTOP) || !ttyq_get(&tty->outq, data)) {
		result = 0;
	} else {
		result = 1;
	}

	spinlock_unlock_irqrestore(&tty->lock, irq);

	if(result) {
		waiter_wakeup(&tty->wwait);
		selwakeup(&tty->sel_write);
	}

	return result;
}

void tty_flush(struct tty* tty, int flags) {
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&tty->lock);

	if(flags & TTY_FLUSH_INPUT) {
		ttyq_clear(&tty->rawq);
		ttyq_clear(&tty->canq);
		tty->canrecq.head  = 0;
		tty->canrecq.tail  = 0;
		tty->canrecq.count = 0;
	}

	if(flags & TTY_FLUSH_OUTPUT) ttyq_clear(&tty->outq);

	spinlock_unlock_irqrestore(&tty->lock, irq);

	if(flags & TTY_FLUSH_INPUT) waiter_wakeup(&tty->rwait);

	if(flags & TTY_FLUSH_OUTPUT) {
		waiter_wakeup(&tty->wwait);
		selwakeup(&tty->sel_write);
	}

	if(flags & TTY_FLUSH_INPUT) tty_pkt_notify(tty, TIOCPKT_FLUSHREAD);
	if(flags & TTY_FLUSH_OUTPUT) tty_pkt_notify(tty, TIOCPKT_FLUSHWRITE);
}

int tty_param(struct tty* tty, const struct termios* termios) {
	intr_flags_t	      irq;
	struct termios	      new_termios;
	const struct tty_ops* ops;
	int		      st;

	mutex_lock(&tty->param_mutex);

	new_termios = *termios;
	ops	    = tty->ops;

	st = 0;

	if(ops != NULL && ops->param != NULL) st = ops->param(tty, &new_termios);

	if(st == 0) {
		unsigned int old_iflag;

		irq	     = spinlock_lock_irqsave(&tty->lock);
		old_iflag    = tty->termios.c_iflag;
		tty->termios = new_termios;
		spinlock_unlock_irqrestore(&tty->lock, irq);

		if((old_iflag & IXON) != (new_termios.c_iflag & IXON)) tty_pkt_notify(tty, (new_termios.c_iflag & IXON) ? TIOCPKT_DOSTOP : TIOCPKT_NOSTOP);

		tty_pkt_notify(tty, TIOCPKT_IOCTL);
	}

	mutex_unlock(&tty->param_mutex);

	return st;
}
