#include <sys/random.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/proc.h>
#include <sys/select.h>
#include <sys/spinlock.h>
#include <sys/time.h>
#include <sys/uaccess.h>
#include <sys/waiter.h>

#include <string.h>

#define SEEDED_BITS 128
#define MAX_BITS    256

static spinlock_t     random_lock;
static waiter_t	      random_rwait;
static struct selinfo random_sel;
static unsigned int   key[8];
static unsigned int   counter;
static int	      entropy_bits;
static unsigned long  last_irq_tick;
static unsigned int   last_irq_vector;

static unsigned int rotl(unsigned int v, int n) {
	return (v << n) | (v >> (32 - n));
}

#define QR(a, b, c, d) \
	do { \
		x[a] += x[b]; \
		x[d] = rotl(x[d] ^ x[a], 16); \
		x[c] += x[d]; \
		x[b] = rotl(x[b] ^ x[c], 12); \
		x[a] += x[b]; \
		x[d] = rotl(x[d] ^ x[a], 8); \
		x[c] += x[d]; \
		x[b] = rotl(x[b] ^ x[c], 7); \
	} while(0)

static void chacha_block(unsigned char out[64]) {
	unsigned int x[16];
	int	     i;

	x[0] = 0x61707865;
	x[1] = 0x3320646e;
	x[2] = 0x79622d32;
	x[3] = 0x6b206574;
	for(i = 0; i < 8; i++) x[4 + i] = key[i];
	x[12] = counter++;
	x[13] = 0;
	x[14] = 0;
	x[15] = 0;

	for(i = 0; i < 10; i++) {
		QR(0, 4, 8, 12);
		QR(1, 5, 9, 13);
		QR(2, 6, 10, 14);
		QR(3, 7, 11, 15);
		QR(0, 5, 10, 15);
		QR(1, 6, 11, 12);
		QR(2, 7, 8, 13);
		QR(3, 4, 9, 14);
	}

	for(i = 0; i < 8; i++) x[4 + i] += key[i];
	x[12] += counter - 1;

	for(i = 0; i < 16; i++) {
		out[i * 4 + 0] = (unsigned char)(x[i] & 0xff);
		out[i * 4 + 1] = (unsigned char)((x[i] >> 8) & 0xff);
		out[i * 4 + 2] = (unsigned char)((x[i] >> 16) & 0xff);
		out[i * 4 + 3] = (unsigned char)((x[i] >> 24) & 0xff);
	}
}

static void random_generate(unsigned char* buf, size_t len) {
	unsigned char block[64];
	size_t	      n;
	int	      i;

	chacha_block(block);
	for(i = 0; i < 8; i++) {
		key[i] = (unsigned int)block[i * 4 + 0] |
			 ((unsigned int)block[i * 4 + 1] << 8) |
			 ((unsigned int)block[i * 4 + 2] << 16) |
			 ((unsigned int)block[i * 4 + 3] << 24);
	}
	counter = 0;

	while(len > 0) {
		chacha_block(block);
		n = len < sizeof(block) ? len : sizeof(block);
		memcpy(buf, block, n);
		buf += n;
		len -= n;
	}
	memset(block, 0, sizeof(block));
}

void entropy_add(const void* data, size_t len, int credit) {
	const unsigned char* p = (const unsigned char*)data;
	intr_flags_t	     irq;
	size_t		     i;
	int		     was_seeded;

	irq	   = spinlock_lock_irqsave(&random_lock);
	was_seeded = entropy_bits >= SEEDED_BITS;

	for(i = 0; i < len; i++) {
		key[i % 8] = rotl(key[i % 8] ^ p[i], 7) + 0x9e3779b9;
	}
	counter++;

	if(credit > 0 && entropy_bits < MAX_BITS) {
		entropy_bits += credit;
		if(entropy_bits > MAX_BITS) entropy_bits = MAX_BITS;
	}

	spinlock_unlock_irqrestore(&random_lock, irq);

	if(!was_seeded && entropy_bits >= SEEDED_BITS) {
		waiter_wakeup(&random_rwait);
		selwakeup(&random_sel);
	}
}

void entropy_irq(unsigned int vector) {
	unsigned int sample[3];
	int	     credit;

	sample[0] = vector;
	sample[1] = (unsigned int)ticks;
	sample[2] = (unsigned int)(ticks >> 16) ^ vector * 2654435761u;

	credit = 0;
	if(ticks != last_irq_tick || vector != last_irq_vector) credit = 2;
	if(ticks != last_irq_tick) {
		last_irq_tick	= ticks;
		last_irq_vector = vector;
	}

	entropy_add(sample, sizeof(sample), credit);
}

void random_init(void) {
	unsigned int sample[4];

	spinlock_init(&random_lock);
	waiter_init(&random_rwait);
	random_sel.proc = NULL;
	memset(key, 0, sizeof(key));
	counter	     = 0;
	entropy_bits = 0;

	sample[0] = (unsigned int)ticks;
	sample[1] = (unsigned int)(uintptr_t)&sample;
	sample[2] = (unsigned int)(uintptr_t)random_init;
	sample[3] = hz;
	entropy_add(sample, sizeof(sample), 0);
}

int sys_getentropy(void* buf, size_t len) {
	unsigned char tmp[256];
	intr_flags_t  irq;
	int	      error;

	if(len > sizeof(tmp)) return -EINVAL;
	if(buf == NULL && len > 0) return -EFAULT;

	irq = spinlock_lock_irqsave(&random_lock);
	random_generate(tmp, len);
	spinlock_unlock_irqrestore(&random_lock, irq);

	error = copyout(buf, tmp, len);
	memset(tmp, 0, sizeof(tmp));
	if(error != 0) return -error;

	return 0;
}

static int random_open(dev_t dev, int flags, int mode) {
	return 0;
}

static int random_close(dev_t dev, int flags, int mode) {
	return 0;
}

static int random_read(dev_t dev, struct uio* uio, int flags) {
	unsigned char buf[512];
	intr_flags_t  irq;
	size_t	      n;
	int	      error;

	irq = spinlock_lock_irqsave(&random_lock);

	if(DEVICE_MINOR(dev) == 0) {
		while(entropy_bits < SEEDED_BITS) {
			if(flags & O_NONBLOCK) {
				spinlock_unlock_irqrestore(&random_lock, irq);
				return EWOULDBLOCK;
			}
			waiter_sleep(&random_rwait, &random_lock, irq);
			if(signal_pending_eintr(proc_current())) {
				spinlock_unlock_irqrestore(&random_lock, irq);
				return EINTR;
			}
		}
	}

	n = uio->uio_resid;
	if(n > sizeof(buf)) n = sizeof(buf);
	random_generate(buf, n);
	spinlock_unlock_irqrestore(&random_lock, irq);

	error = uiomove(buf, n, uio);
	memset(buf, 0, sizeof(buf));

	return error;
}

static int random_write(dev_t dev, struct uio* uio, int flags) {
	unsigned char buf[512];
	size_t	      n;
	int	      error;

	n = uio->uio_resid;
	if(n > sizeof(buf)) n = sizeof(buf);

	error = uiomove(buf, n, uio);
	if(error != 0) return error;

	entropy_add(buf, n, 0);
	memset(buf, 0, sizeof(buf));

	return 0;
}

static int random_poll(dev_t dev, int events) {
	int ready = 0;

	if(events & SEL_READ) {
		if(DEVICE_MINOR(dev) != 0 || entropy_bits >= SEEDED_BITS)
			ready |= SEL_READ;
	}
	if(events & SEL_WRITE) ready |= SEL_WRITE;

	return ready;
}

static struct selinfo* random_selinfo(dev_t dev, int write) {
	return write ? NULL : &random_sel;
}

static int random_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	return ENOTTY;
}

struct cdevsw random_cdevsw = {
    random_open,
    random_close,
    random_read,
    random_write,
    random_ioctl,
    random_poll,
    random_selinfo};
