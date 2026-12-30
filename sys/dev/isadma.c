#include <sys/errno.h>
#include <sys/io.h>
#include <sys/spinlock.h>

#include "isadma.h"

/* channels 0-3: first  8237 8-bit
 *          5-7: second 8237 16-bit words
 * 2 and 4 are the cascade channels never claimed
 */
static const unsigned char isadma_addr[8]  = {0x00, 0x02, 0x04, 0x06, 0xc0, 0xc4, 0xc8, 0xcc};
static const unsigned char isadma_count[8] = {0x01, 0x03, 0x05, 0x07, 0xc2, 0xc6, 0xca, 0xce};
static const unsigned char isadma_page[8]  = {0x87, 0x83, 0x81, 0x82, 0x8f, 0x8b, 0x89, 0x8a};

static spinlock_t   isadma_lock;
static unsigned int isadma_claimed; /* bit per channel */

static int isadma_valid(int channel) {
	return channel == 0 || channel == 1 || channel == 3 ||
	       channel == 5 || channel == 6 || channel == 7;
}

static unsigned char isadma_mask_reg(int channel) {
	return channel >= 4 ? 0xd4 : 0x0a;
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
	outb(isadma_mask_reg(channel), 0x04 | (channel & 3)); /* mask channel */
	isadma_claimed &= ~(1u << channel);
	spinlock_unlock_irqrestore(&isadma_lock, flags);
}

static int isadma_setup(struct dma_channel* chan, unsigned int phys, int len, enum dma_direction dir, int dma_flags) {
	intr_flags_t flags;
	int	     channel = chan->channel;

	if(!isadma_valid(channel)) return -EINVAL;
	if(channel >= 4) {
		/* 16-bit: len is bytes, count register holds words */
		if(len < 2 || len > 131072 || (len & 1) != 0 || (phys & 1) != 0) return -EINVAL;
		if(((phys & 0x1ffff) + (unsigned int)len) > 0x20000) return -EINVAL; /* 128KB boundary */
	} else {
		if(len < 1 || len > 65536) return -EINVAL;
		if(((phys & 0xffff) + (unsigned int)len) > 0x10000) return -EINVAL; /* 64KB boundary */
	}
	if(phys >= 0x1000000 || (unsigned int)len > 0x1000000 - phys) return -EINVAL;

	flags = spinlock_lock_irqsave(&isadma_lock);
	if((isadma_claimed & (1u << channel)) == 0) {
		spinlock_unlock_irqrestore(&isadma_lock, flags);
		return -EINVAL;
	}
	outb(isadma_mask_reg(channel), 0x04 | (channel & 3)); /* mask channel */
	outb(channel >= 4 ? 0xd8 : 0x0c, 0);		      /* clear flip-flop */
	outb(channel >= 4 ? 0xd6 : 0x0b,
	     (dir == DMA_TO_DEVICE ? 0x48 : 0x44) | (dma_flags & DMA_AUTOINIT ? 0x10 : 0) | (channel & 3));
	if(channel >= 4) {
		unsigned int word  = phys >> 1;
		int	     count = len / 2;

		outb(isadma_addr[channel], word & 0xff);
		outb(isadma_addr[channel], (word >> 8) & 0xff);
		outb(isadma_page[channel], (phys >> 16) & 0xfe);
		outb(isadma_count[channel], (count - 1) & 0xff);
		outb(isadma_count[channel], ((count - 1) >> 8) & 0xff);
	} else {
		outb(isadma_addr[channel], phys & 0xff);
		outb(isadma_addr[channel], (phys >> 8) & 0xff);
		outb(isadma_page[channel], (phys >> 16) & 0xff);
		outb(isadma_count[channel], (len - 1) & 0xff);
		outb(isadma_count[channel], ((len - 1) >> 8) & 0xff);
	}
	outb(isadma_mask_reg(channel), channel & 3); /* unmask channel */
	spinlock_unlock_irqrestore(&isadma_lock, flags);
	return 0;
}

static void isadma_mask(struct dma_channel* chan) {
	intr_flags_t flags;

	if(!isadma_valid(chan->channel)) return;
	flags = spinlock_lock_irqsave(&isadma_lock);
	outb(isadma_mask_reg(chan->channel), 0x04 | (chan->channel & 3));
	spinlock_unlock_irqrestore(&isadma_lock, flags);
}

struct dma_transport isadma_transport = {
    "isadma",
    isadma_acquire,
    isadma_release,
    isadma_setup,
    isadma_mask};
