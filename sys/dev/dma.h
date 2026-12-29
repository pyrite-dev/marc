#ifndef __DMA_H__
#define __DMA_H__

enum dma_direction {
	DMA_TO_DEVICE,	/* memory to device */
	DMA_FROM_DEVICE /* device to memory */
};

struct dma_channel;

struct dma_transport {
	const char* name;

	int (*acquire)(struct dma_transport* transport, int channel, struct dma_channel* chan);
	void (*release)(struct dma_channel* chan);

	int (*setup)(struct dma_channel* chan, unsigned int phys, int len, enum dma_direction dir);
	void (*mask)(struct dma_channel* chan);
};

struct dma_channel {
	struct dma_transport* transport;
	int		      channel;
};

int  dma_acquire(struct dma_transport* transport, int channel, struct dma_channel* chan);
void dma_release(struct dma_channel* chan);
int  dma_setup(struct dma_channel* chan, unsigned int phys, int len, enum dma_direction dir);
void dma_mask(struct dma_channel* chan);

#endif
