#include <sys/pty.h>
#include <sys/tty.h>
#include <sys/termios.h>
#include <sys/errno.h>
#include <sys/cdev.h>
#include <sys/device.h>
#include <sys/major.h>
#include <sys/ioctl.h>
#include <sys/fcntl.h>
#include <sys/proc.h>
#include <signal.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NPTY	  8  /* legacy fixed pairs, /dev/ptypN + /dev/ttypN */
#define PTY_MAX	  32 /* total pairs, dynamic ones pooled past NPTY */
#define PKTQ_SIZE 32

struct pty {
	struct tty    tty;
	struct device device;
	struct pty*   next;

	spinlock_t     lock;
	waiter_t       rwait;
	struct selinfo sel_read;
	struct selinfo sel_write;

	int    minor;
	int    master_open;
	int    slave_opened;
	int    allocated; /* master open: slave node exists in ptyfs */
	int    locked;	  /* slave open waits for unlockpt */
	uid_t  uid;
	gid_t  gid;
	mode_t mode;

	unsigned char pktq[PKTQ_SIZE];
	unsigned int  pkt_head;
	unsigned int  pkt_tail;
	unsigned int  pkt_count;

	/* remainder of a control packet that did not fit */
	unsigned char pkt_rest[1 + sizeof(struct termios)];
	unsigned int  pkt_rest_len;
	unsigned int  pkt_rest_off;

	struct termios pkt_termios;
};

static struct pty ptys[NPTY];

static struct pty* pty_list;
static spinlock_t  pty_list_lock;

static struct pty* pty_from_tty(struct tty* tty) {
	return (struct pty*)tty;
}

static void pty_wake_master(struct pty* pty) {
	waiter_wakeup(&pty->rwait);
	selwakeup(&pty->sel_read);
}

static void pty_start(struct tty* tty) {
	pty_wake_master(pty_from_tty(tty));
}

static void pty_slave_closed(struct tty* tty) {
	struct pty*  pty = pty_from_tty(tty);
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&pty->lock);
	if(tty->open_count == 0) pty->slave_opened = 1;
	spinlock_unlock_irqrestore(&pty->lock, irq);

	pty_wake_master(pty);
}

static void pty_pkt_notify(struct tty* tty, int flags) {
	struct pty*  pty = pty_from_tty(tty);
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&pty->lock);

	if(flags == TIOCPKT_IOCTL) pty->pkt_termios = tty->termios;

	if(pty->pkt_count < PKTQ_SIZE) {
		pty->pktq[pty->pkt_tail] = (unsigned char)flags;
		pty->pkt_tail		 = (pty->pkt_tail + 1) % PKTQ_SIZE;
		pty->pkt_count++;
	}

	spinlock_unlock_irqrestore(&pty->lock, irq);

	pty_wake_master(pty);
}

static const struct tty_ops pty_tty_ops = {
    pty_start,
    NULL,
    NULL,
    NULL,
    pty_pkt_notify,
    pty_slave_closed};

static struct pty* pty_find_locked(int minor) {
	struct pty* pty;

	for(pty = pty_list; pty != NULL; pty = pty->next) {
		if(pty->minor == minor) return pty;
	}

	return NULL;
}

static struct pty* pty_lookup(dev_t dev) {
	struct pty*  pty;
	intr_flags_t irq;

	if(DEVICE_MAJOR(dev) != CDEV_MAJOR_PTY && DEVICE_MAJOR(dev) != CDEV_MAJOR_PTYSLAVE) return NULL;

	irq = spinlock_lock_irqsave(&pty_list_lock);
	pty = pty_find_locked((int)DEVICE_MINOR(dev));
	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	return pty;
}

static int pty_readable_locked(struct pty* pty) {
	intr_flags_t irq;
	int	     readable;

	if(pty->pkt_rest_off < pty->pkt_rest_len) return 1;
	if(pty->tty.pktmode && pty->pkt_count != 0) return 1;

	irq	 = spinlock_lock_irqsave(&pty->tty.lock);
	readable = (pty->tty.outq.count != 0 && !(pty->tty.state & TS_TTSTOP)) || (pty->slave_opened && pty->tty.open_count == 0);
	spinlock_unlock_irqrestore(&pty->tty.lock, irq);

	return readable;
}

static int pty_master_open_locked(struct pty* pty, int locked) {
	proc_t*	     proc;
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&pty->lock);

	if(pty->master_open) {
		spinlock_unlock_irqrestore(&pty->lock, irq);
		return EBUSY;
	}

	pty->master_open  = 1;
	pty->slave_opened = pty->tty.open_count != 0;
	pty->pkt_head	  = 0;
	pty->pkt_tail	  = 0;
	pty->pkt_count	  = 0;
	pty->pkt_rest_len = 0;
	pty->pkt_rest_off = 0;

	spinlock_unlock_irqrestore(&pty->lock, irq);

	irq		 = spinlock_lock_irqsave(&pty->tty.lock);
	pty->tty.pktmode = 0;
	pty->tty.state &= ~TS_HANGUP;
	pty->tty.t_pgrp = 0;
	spinlock_unlock_irqrestore(&pty->tty.lock, irq);

	proc = proc_current();

	pty->allocated = 1;
	pty->locked    = locked;
	pty->uid       = proc != NULL ? proc->euid : 0;
	pty->gid       = proc != NULL ? proc->egid : 0;
	pty->mode      = 0620;

	return 0;
}

static int pty_open(dev_t dev, int flags, int mode) {
	struct pty*  pty = pty_lookup(dev);
	intr_flags_t irq;
	int	     error;

	if(pty == NULL) return ENXIO;

	irq   = spinlock_lock_irqsave(&pty_list_lock);
	error = pty_master_open_locked(pty, 0);
	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	return error;
}

static void pty_setup(struct pty* pty, int minor) {
	memset(pty, 0, sizeof(*pty));

	spinlock_init(&pty->lock);
	waiter_init(&pty->rwait);

	tty_init(&pty->tty, &pty_tty_ops);

	pty->minor	  = minor;
	pty->device.name  = "pty";
	pty->device.unit  = (unsigned int)minor;
	pty->device.softc = &pty->tty;
	pty->tty.device	  = &pty->device;
	pty->tty.dev	  = DEVICE_MAKE(CDEV_MAJOR_PTYSLAVE, minor);
	pty->tty.state |= TS_HANGUP;
	pty->mode = 0620;
}

int pty_open_ptmx(dev_t* result) {
	struct pty*  fresh = NULL;
	struct pty*  pty;
	intr_flags_t irq;
	int	     minor;
	int	     error;

	for(;;) {
		irq = spinlock_lock_irqsave(&pty_list_lock);

		for(minor = 0; minor < PTY_MAX; minor++) {
			pty = pty_find_locked(minor);
			if(pty == NULL) break;
			if(!pty->allocated && !pty->master_open && pty->tty.open_count == 0) break;
		}

		if(minor >= PTY_MAX) {
			spinlock_unlock_irqrestore(&pty_list_lock, irq);
			free(fresh);
			return ENOSPC;
		}

		if(pty != NULL) {
			error = pty_master_open_locked(pty, 1);
			spinlock_unlock_irqrestore(&pty_list_lock, irq);
			free(fresh);
			if(error != 0) return error;
			break;
		}

		spinlock_unlock_irqrestore(&pty_list_lock, irq);

		if(fresh == NULL) {
			fresh = malloc(sizeof(*fresh));
			if(fresh == NULL) return ENOMEM;
		}
		pty_setup(fresh, minor);

		irq = spinlock_lock_irqsave(&pty_list_lock);
		if(pty_find_locked(minor) == NULL) {
			fresh->next = pty_list;
			pty_list    = fresh;
			pty	    = fresh;
			fresh	    = NULL;
			error	    = pty_master_open_locked(pty, 1);
			spinlock_unlock_irqrestore(&pty_list_lock, irq);
			if(error != 0) return error;
			break;
		}
		spinlock_unlock_irqrestore(&pty_list_lock, irq);
	}

	tty_flush(&pty->tty, TTY_FLUSH_INPUT | TTY_FLUSH_OUTPUT);

	irq = spinlock_lock_irqsave(&pty->tty.lock);
	tty_defaults(&pty->tty);
	pty->tty.ws_row = 0;
	pty->tty.ws_col = 0;
	spinlock_unlock_irqrestore(&pty->tty.lock, irq);

	*result = DEVICE_MAKE(CDEV_MAJOR_PTY, pty->minor);

	return 0;
}

int pty_slave_allocated(int minor) {
	struct pty*  pty;
	intr_flags_t irq;
	int	     allocated;

	irq	  = spinlock_lock_irqsave(&pty_list_lock);
	pty	  = pty_find_locked(minor);
	allocated = pty != NULL && pty->allocated;
	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	return allocated;
}

int pty_allocated_minor(unsigned int index, int* minor) {
	intr_flags_t irq;
	int	     i;

	irq = spinlock_lock_irqsave(&pty_list_lock);

	for(i = 0; i < PTY_MAX; i++) {
		struct pty* pty = pty_find_locked(i);

		if(pty == NULL || !pty->allocated) continue;
		if(index == 0) {
			*minor = i;
			spinlock_unlock_irqrestore(&pty_list_lock, irq);
			return 0;
		}
		index--;
	}

	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	return ENOENT;
}

int pty_slave_info(int minor, uid_t* uid, gid_t* gid, mode_t* mode) {
	struct pty*  pty;
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&pty_list_lock);
	pty = pty_find_locked(minor);
	if(pty == NULL) {
		spinlock_unlock_irqrestore(&pty_list_lock, irq);
		return ENOENT;
	}
	*uid  = pty->uid;
	*gid  = pty->gid;
	*mode = pty->mode;
	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	return 0;
}

int pty_slave_chmod(int minor, mode_t mode) {
	struct pty*  pty;
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&pty_list_lock);
	pty = pty_find_locked(minor);
	if(pty == NULL) {
		spinlock_unlock_irqrestore(&pty_list_lock, irq);
		return ENOENT;
	}
	pty->mode = mode & 07777;
	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	return 0;
}

int pty_slave_chown(int minor, uid_t uid, gid_t gid) {
	struct pty*  pty;
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&pty_list_lock);
	pty = pty_find_locked(minor);
	if(pty == NULL) {
		spinlock_unlock_irqrestore(&pty_list_lock, irq);
		return ENOENT;
	}
	if(uid != (uid_t)-1) pty->uid = uid;
	if(gid != (gid_t)-1) pty->gid = gid;
	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	return 0;
}

static int pty_close(dev_t dev, int flags, int mode) {
	struct pty*  pty = pty_lookup(dev);
	intr_flags_t list_irq;
	intr_flags_t irq;
	pid_t	     pgrp;

	if(pty == NULL) return ENXIO;

	list_irq = spinlock_lock_irqsave(&pty_list_lock);

	pty->allocated = 0;
	pty->locked    = 0;

	irq		  = spinlock_lock_irqsave(&pty->lock);
	pty->master_open  = 0;
	pty->slave_opened = 0;
	spinlock_unlock_irqrestore(&pty->lock, irq);

	irq		 = spinlock_lock_irqsave(&pty->tty.lock);
	pty->tty.pktmode = 0;
	pty->tty.state |= TS_HANGUP;
	pgrp = pty->tty.t_pgrp;
	spinlock_unlock_irqrestore(&pty->tty.lock, irq);

	spinlock_unlock_irqrestore(&pty_list_lock, list_irq);

	if(pgrp != 0) proc_post_signal_group(pgrp, SIGHUP);

	waiter_wakeup(&pty->tty.rwait);
	selwakeup(&pty->tty.sel_read);

	return 0;
}

static int pty_read(dev_t dev, struct uio* uio, int flags) {
	struct pty*   pty = pty_lookup(dev);
	unsigned char buf[512];
	size_t	      n;
	intr_flags_t  irq;
	int	      error;

	if(pty == NULL) return ENXIO;
	if(uio->uio_resid == 0) return 0;

	irq = spinlock_lock_irqsave(&pty->lock);

	while(!pty_readable_locked(pty)) {
		if(flags & O_NONBLOCK) {
			spinlock_unlock_irqrestore(&pty->lock, irq);
			return EWOULDBLOCK;
		}

		waiter_sleep(&pty->rwait, &pty->lock, irq);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&pty->lock, irq);
			return EINTR;
		}
	}

	/* control packet first */
	if(pty->pkt_rest_off < pty->pkt_rest_len || (pty->tty.pktmode && pty->pkt_count != 0)) {
		if(pty->pkt_rest_off >= pty->pkt_rest_len) {
			unsigned char c = pty->pktq[pty->pkt_head];

			pty->pkt_head = (pty->pkt_head + 1) % PKTQ_SIZE;
			pty->pkt_count--;

			pty->pkt_rest[0]  = c;
			pty->pkt_rest_len = 1;
			pty->pkt_rest_off = 0;

			if(c == TIOCPKT_IOCTL) {
				memcpy(pty->pkt_rest + 1, &pty->pkt_termios, sizeof(struct termios));
				pty->pkt_rest_len += sizeof(struct termios);
			}
		}

		n = pty->pkt_rest_len - pty->pkt_rest_off;
		if(n > uio->uio_resid) n = uio->uio_resid;

		memcpy(buf, pty->pkt_rest + pty->pkt_rest_off, n);
		pty->pkt_rest_off += n;

		spinlock_unlock_irqrestore(&pty->lock, irq);

		return uiomove(buf, n, uio);
	}

	spinlock_unlock_irqrestore(&pty->lock, irq);

	/* slave closed and drained: EOF */
	irq = spinlock_lock_irqsave(&pty->tty.lock);
	if(pty->tty.outq.count == 0) {
		spinlock_unlock_irqrestore(&pty->tty.lock, irq);
		return 0;
	}
	spinlock_unlock_irqrestore(&pty->tty.lock, irq);

	n = 0;

	if(pty->tty.pktmode) buf[n++] = TIOCPKT_DATA;

	while(n < sizeof(buf) && n < uio->uio_resid && tty_output_getc(&pty->tty, &buf[n])) n++;

	if(n == 0 || (pty->tty.pktmode && n == 1)) return EWOULDBLOCK;

	error = uiomove(buf, n, uio);

	return error;
}

static int pty_write(dev_t dev, struct uio* uio, int flags) {
	struct pty*   pty = pty_lookup(dev);
	unsigned char c;
	int	      error;

	if(pty == NULL) return ENXIO;

	if(pty->slave_opened && pty->tty.open_count == 0) return EIO;

	while(uio->uio_resid != 0) {
		error = uiomove(&c, 1, uio);
		if(error != 0) return error;

		tty_input(&pty->tty, c, 0);
	}

	return 0;
}

static int pty_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct pty*  pty = pty_lookup(dev);
	intr_flags_t irq;

	if(pty == NULL) return ENXIO;

	if(cmd == TIOCGPTN) {
		*(unsigned int*)data = (unsigned int)pty->minor;
		return 0;
	}

	if(cmd == TIOCSPTLCK || cmd == TIOCGPTLCK || cmd == TIOCGRANTPT) {
		proc_t* proc = proc_current();

		irq = spinlock_lock_irqsave(&pty_list_lock);
		if(cmd == TIOCSPTLCK) pty->locked = *(int*)data != 0;
		else if(cmd == TIOCGPTLCK)
			*(int*)data = pty->locked;
		else {
			pty->uid  = proc != NULL ? proc->euid : 0;
			pty->gid  = proc != NULL ? proc->egid : 0;
			pty->mode = 0620;
		}
		spinlock_unlock_irqrestore(&pty_list_lock, irq);

		return 0;
	}

	if(cmd == TIOCPKT) {
		irq		  = spinlock_lock_irqsave(&pty->lock);
		pty->pkt_head	  = 0;
		pty->pkt_tail	  = 0;
		pty->pkt_count	  = 0;
		pty->pkt_rest_len = 0;
		pty->pkt_rest_off = 0;
		spinlock_unlock_irqrestore(&pty->lock, irq);

		irq		 = spinlock_lock_irqsave(&pty->tty.lock);
		pty->tty.pktmode = *(int*)data != 0;
		spinlock_unlock_irqrestore(&pty->tty.lock, irq);

		return 0;
	}

	return tty_ioctl(&pty->tty, cmd, data, flags);
}

struct cdevsw pty_cdevsw = {
    pty_open,
    pty_close,
    pty_read,
    pty_write,
    pty_ioctl};

static int pty_slave_open(dev_t dev, int flags, int mode) {
	struct pty*  pty = pty_lookup(dev);
	proc_t*	     proc;
	intr_flags_t irq;
	int	     allocated;
	int	     locked;
	uid_t	     uid;
	gid_t	     gid;
	mode_t	     perm;

	if(pty == NULL) return ENXIO;

	irq	  = spinlock_lock_irqsave(&pty_list_lock);
	allocated = pty->allocated;
	locked	  = pty->locked;
	uid	  = pty->uid;
	gid	  = pty->gid;
	perm	  = pty->mode;
	spinlock_unlock_irqrestore(&pty_list_lock, irq);

	/* unallocated pairs keep the legacy slave-first behaviour */
	if(allocated) {
		int want;
		int bits;
		int i;

		if(locked) return EIO;

		proc = proc_current();
		if(proc != NULL && proc->euid != 0) {
			want = (flags & 3) == O_RDONLY ? 4 : (flags & 3) == O_WRONLY ? 2
										     : 6;

			if(proc->euid == uid) {
				bits = (perm >> 6) & 7;
			} else {
				bits = perm & 7;
				if(proc->egid == gid) bits = (perm >> 3) & 7;
				for(i = 0; i < proc->ngroups; i++) {
					if(proc->groups[i] == gid) bits = (perm >> 3) & 7;
				}
			}

			if((bits & want) != want) return EACCES;
		}
	}

	return tty_open(&pty->tty, flags, mode);
}

static int pty_slave_close(dev_t dev, int flags, int mode) {
	struct pty* pty = pty_lookup(dev);

	if(pty == NULL) return ENXIO;

	return tty_close(&pty->tty);
}

static int pty_slave_read(dev_t dev, struct uio* uio, int flags) {
	struct pty* pty = pty_lookup(dev);

	if(pty == NULL) return ENXIO;

	return tty_read(&pty->tty, uio, flags);
}

static int pty_slave_write(dev_t dev, struct uio* uio, int flags) {
	struct pty* pty = pty_lookup(dev);

	if(pty == NULL) return ENXIO;

	return tty_write(&pty->tty, uio, flags);
}

static int pty_slave_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct pty* pty = pty_lookup(dev);

	if(pty == NULL) return ENXIO;

	return tty_ioctl(&pty->tty, cmd, data, flags);
}

struct cdevsw pty_slave_cdevsw = {
    pty_slave_open,
    pty_slave_close,
    pty_slave_read,
    pty_slave_write,
    pty_slave_ioctl};

int pty_poll(dev_t dev, int events) {
	struct pty*  pty = pty_lookup(dev);
	intr_flags_t irq;
	int	     ready = 0;

	if(pty == NULL) return events;

	if(DEVICE_MAJOR(dev) == CDEV_MAJOR_PTYSLAVE) return tty_poll(&pty->tty, events);

	if(events & SEL_WRITE) ready |= SEL_WRITE;

	if(events & SEL_READ) {
		irq = spinlock_lock_irqsave(&pty->lock);
		if(pty_readable_locked(pty)) ready |= SEL_READ;
		spinlock_unlock_irqrestore(&pty->lock, irq);
	}

	return ready;
}

struct selinfo* pty_selinfo(dev_t dev, int write) {
	struct pty* pty = pty_lookup(dev);

	if(pty == NULL) return NULL;

	if(DEVICE_MAJOR(dev) == CDEV_MAJOR_PTYSLAVE) return write ? &pty->tty.sel_write : &pty->tty.sel_read;

	return write ? &pty->sel_write : &pty->sel_read;
}

int pty_fionread(dev_t dev) {
	struct pty*  pty = pty_lookup(dev);
	intr_flags_t irq;
	int	     count;

	if(pty == NULL) return 0;

	if(DEVICE_MAJOR(dev) == CDEV_MAJOR_PTYSLAVE) return tty_fionread(&pty->tty);

	irq   = spinlock_lock_irqsave(&pty->tty.lock);
	count = (int)pty->tty.outq.count;
	spinlock_unlock_irqrestore(&pty->tty.lock, irq);

	return count;
}

void pty_init(void) {
	int i;

	spinlock_init(&pty_list_lock);
	pty_list = NULL;

	for(i = 0; i < NPTY; i++) {
		struct pty* pty = &ptys[i];
		char	    name[16];

		pty_setup(pty, i);

		pty->next = pty_list;
		pty_list  = pty;

		snprintf(name, sizeof(name), "ttyp%d", i);
		cdev_register_device(pty->tty.dev, &pty->device, name);

		snprintf(name, sizeof(name), "ptyp%d", i);
		cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_PTY, i), NULL, name);
	}

	cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_PTY, PTY_MINOR_PTMX), NULL, "ptmx");
}
