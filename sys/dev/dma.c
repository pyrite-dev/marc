#include <sys/errno.h>

#include "dma.h"

#include <stddef.h>

int dma_acquire(struct dma_transport* transport, int channel, struct dma_channel* chan) {
	struct dma_channel tmp;
	int		   error;

	if(transport == NULL || chan == NULL) return -EINVAL;
	tmp.transport = NULL;
	tmp.channel   = -1;
	error	      = transport->acquire(transport, channel, &tmp);
	if(error == 0) *chan = tmp;
	return error;
}

void dma_release(struct dma_channel* chan) {
	if(chan == NULL || chan->transport == NULL) return;
	chan->transport->release(chan);
	chan->transport = NULL;
	chan->channel	= -1;
}

int dma_setup(struct dma_channel* chan, unsigned int phys, int len, enum dma_direction dir, int flags) {
	if(chan == NULL || chan->transport == NULL) return -EINVAL;
	if(dir != DMA_TO_DEVICE && dir != DMA_FROM_DEVICE) return -EINVAL;
	if(flags & ~DMA_AUTOINIT) return -EINVAL;
	return chan->transport->setup(chan, phys, len, dir, flags);
}

void dma_mask(struct dma_channel* chan) {
	if(chan == NULL || chan->transport == NULL) return;
	chan->transport->mask(chan);
}
