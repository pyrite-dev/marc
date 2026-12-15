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
#include <string.h>

#define NPTY	  8
#define PKTQ_SIZE 32

struct pty {
	struct tty    tty;
	struct device device;

	spinlock_t     lock;
	waiter_t       rwait;
	struct selinfo sel_read;
	struct selinfo sel_write;

	int master_open;
	int slave_opened;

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

static struct pty* pty_lookup(dev_t dev) {
	unsigned int minor = DEVICE_MINOR(dev);

	if((DEVICE_MAJOR(dev) != CDEV_MAJOR_PTY && DEVICE_MAJOR(dev) != CDEV_MAJOR_PTYSLAVE) || minor >= NPTY) return NULL;

	return &ptys[minor];
}

/* pty->lock held */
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

static int pty_open(dev_t dev, int flags, int mode) {
	struct pty*  pty = pty_lookup(dev);
	intr_flags_t irq;

	if(pty == NULL) return ENXIO;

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

	return 0;
}

static int pty_close(dev_t dev, int flags, int mode) {
	struct pty*  pty = pty_lookup(dev);
	intr_flags_t irq;
	pid_t	     pgrp;

	if(pty == NULL) return ENXIO;

	irq		  = spinlock_lock_irqsave(&pty->lock);
	pty->master_open  = 0;
	pty->slave_opened = 0;
	spinlock_unlock_irqrestore(&pty->lock, irq);

	irq		 = spinlock_lock_irqsave(&pty->tty.lock);
	pty->tty.pktmode = 0;
	pty->tty.state |= TS_HANGUP;
	pgrp = pty->tty.t_pgrp;
	spinlock_unlock_irqrestore(&pty->tty.lock, irq);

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
	struct pty* pty = pty_lookup(dev);

	if(pty == NULL) return ENXIO;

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

	for(i = 0; i < NPTY; i++) {
		struct pty* pty = &ptys[i];
		char	    name[16];

		memset(pty, 0, sizeof(*pty));

		spinlock_init(&pty->lock);
		waiter_init(&pty->rwait);

		tty_init(&pty->tty, &pty_tty_ops);

		pty->device.name  = "pty";
		pty->device.unit  = i;
		pty->device.softc = &pty->tty;
		pty->tty.device	  = &pty->device;
		pty->tty.dev	  = DEVICE_MAKE(CDEV_MAJOR_PTYSLAVE, i);
		pty->tty.state |= TS_HANGUP;

		snprintf(name, sizeof(name), "ttyp%d", i);
		cdev_register_device(pty->tty.dev, &pty->device, name);

		snprintf(name, sizeof(name), "ptyp%d", i);
		cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_PTY, i), NULL, name);
	}
}
