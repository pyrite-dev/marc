#include <sys/errno.h>
#include <sys/io.h>
#include <sys/spinlock.h>

#include "isadma.h"

static const unsigned char isadma_addr[4]  = {0x00, 0x02, 0x04, 0x06};
static const unsigned char isadma_count[4] = {0x01, 0x03, 0x05, 0x07};
static const unsigned char isadma_page[4]  = {0x87, 0x83, 0x81, 0x82};

static spinlock_t   isadma_lock;
static unsigned int isadma_claimed; /* bit per channel, 2 is never claimed */

static int isadma_valid(int channel) {
	return channel == 0 || channel == 1 || channel == 3;
}

static int isadma_acquire(struct dma_transport* transport, int channel, struct dma_channel* chan) {
	intr_flags_t flags;

	if(!isadma_valid(channel)) return -EINVAL;
	flags = spinlock_lock_irqsave(&isadma_lock);
	if(isadma_claimed & (1u << channel)) {
		spinlock_unlock_irqrestore(&isadma_lock, flags);
		return -EBUSY;
	}
	isadma_claimed |= 1u << channel;
	spinlock_unlock_irqrestore(&isadma_lock, flags);
	chan->transport = transport;
	chan->channel	= channel;
	return 0;
}

static void isadma_release(struct dma_channel* chan) {
	intr_flags_t flags;
	int	     channel = chan->channel;

	if(!isadma_valid(channel)) return;
	flags = spinlock_lock_irqsave(&isadma_lock);
	outb(0x0a, 0x04 | channel); /* mask channel */
	isadma_claimed &= ~(1u << channel);
	spinlock_unlock_irqrestore(&isadma_lock, flags);
}

static int isadma_setup(struct dma_channel* chan, unsigned int phys, int len, enum dma_direction dir) {
	intr_flags_t flags;
	int	     channel = chan->channel;

	if(!isadma_valid(channel)) return -EINVAL;
	if(len < 1 || len > 65536) return -EINVAL;
	if(phys >= 0x1000000 || (unsigned int)len > 0x1000000 - phys) return -EINVAL;
	if(((phys & 0xffff) + (unsigned int)len) > 0x10000) return -EINVAL; /* 64KB boundary */

	flags = spinlock_lock_irqsave(&isadma_lock);
	if((isadma_claimed & (1u << channel)) == 0) {
		spinlock_unlock_irqrestore(&isadma_lock, flags);
		return -EINVAL;
	}
	outb(0x0a, 0x04 | channel); /* mask channel */
	outb(0x0c, 0);		    /* clear flip-flop */
	/* single mode, no auto-init; 0x48 read, 0x44 write */
	outb(0x0b, (dir == DMA_TO_DEVICE ? 0x48 : 0x44) | channel);
	outb(isadma_addr[channel], phys & 0xff);
	outb(isadma_addr[channel], (phys >> 8) & 0xff);
	outb(isadma_page[channel], (phys >> 16) & 0xff);
	outb(isadma_count[channel], (len - 1) & 0xff);
	outb(isadma_count[channel], ((len - 1) >> 8) & 0xff);
	outb(0x0a, channel); /* unmask channel */
	spinlock_unlock_irqrestore(&isadma_lock, flags);
	return 0;
}

static void isadma_mask(struct dma_channel* chan) {
	intr_flags_t flags;

	if(!isadma_valid(chan->channel)) return;
	flags = spinlock_lock_irqsave(&isadma_lock);
	outb(0x0a, 0x04 | chan->channel);
	spinlock_unlock_irqrestore(&isadma_lock, flags);
}

struct dma_transport isadma_transport = {
    "isadma",
    isadma_acquire,
    isadma_release,
    isadma_setup,
    isadma_mask};
