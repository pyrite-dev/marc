#include <sys/klog.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/msgbuf.h>
#include <sys/proc.h>
#include <sys/spinlock.h>
#include <sys/waiter.h>

static spinlock_t     klog_lock;
static waiter_t	      klog_rwait;
static struct selinfo klog_sel;

void klog_init(void) {
	spinlock_init(&klog_lock);
	waiter_init(&klog_rwait);
	klog_sel.proc = NULL;
}

void klog_wakeup(void) {
	waiter_wakeup(&klog_rwait);
	selwakeup(&klog_sel);
}

int klog_poll(int events, unsigned int pos) {
	int ready = 0;

	if((events & SEL_READ) && msgbuf_avail(pos) > 0) ready |= SEL_READ;
	if(events & SEL_WRITE) ready |= SEL_WRITE;

	return ready;
}

struct selinfo* klog_selinfo(void) {
	return &klog_sel;
}

static int klog_open(dev_t dev, int flags, int mode) {
	return 0;
}

static int klog_close(dev_t dev, int flags, int mode) {
	return 0;
}

static int klog_read(dev_t dev, struct uio* uio, int flags) {
	intr_flags_t irq;
	char	     buf[512];
	size_t	     n;
	size_t	     i;
	int	     c;
	int	     error;
	unsigned int pos;

	pos = (unsigned int)uio->uio_offset;

	irq = spinlock_lock_irqsave(&klog_lock);

	while(msgbuf_avail(pos) == 0) {
		if(flags & O_NONBLOCK) {
			spinlock_unlock_irqrestore(&klog_lock, irq);
			return EWOULDBLOCK;
		}

		waiter_sleep(&klog_rwait, &klog_lock, irq);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&klog_lock, irq);
			return EINTR;
		}
	}

	n = uio->uio_resid;
	if(n > sizeof(buf)) n = sizeof(buf);

	for(i = 0; i < n; i++) {
		c = msgbuf_peek(&pos);
		if(c < 0) break;
		buf[i] = (char)c;
	}

	spinlock_unlock_irqrestore(&klog_lock, irq);

	uio->uio_offset = (off_t)(pos - i);
	error		= uiomove(buf, i, uio);

	return error;
}

static int klog_write(dev_t dev, struct uio* uio, int flags) {
	return EINVAL;
}

static int klog_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	return ENOTTY;
}

struct cdevsw klog_cdevsw = {
    klog_open,
    klog_close,
    klog_read,
    klog_write,
    klog_ioctl};
