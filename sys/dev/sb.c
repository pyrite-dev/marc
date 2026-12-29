#include <sys/device.h>
#include <sys/interrupt.h>
#include <sys/bus.h>
#include <sys/cons.h>
#include <sys/audio.h>
#include <sys/audiodev.h>
#include <sys/errno.h>

#include "sb.h"
#include "dma.h"
#include "isadma.h"

#include <stdlib.h>
#include <string.h>

struct sb_softc {
	struct audio audio;

	bus_space_t	   space;
	int		   irq;
	int		   dma;
	struct dma_channel dma_chan;
	int		   vector;
	int		   version_major;
	int		   version_minor;
	unsigned char*	   dma_raw;
	unsigned char*	   dma_buf;
};

static int sb_dsp_write(struct sb_softc* softc, unsigned char value) {
	int i;

	for(i = 0; i < 100000; i++) {
		if((bus_space_read8(&softc->space, SB_WRITE) & 0x80) == 0) {
			bus_space_write8(&softc->space, SB_WRITE, value);
			return 0;
		}
	}
	return -1;
}

static int sb_dsp_read(struct sb_softc* softc) {
	int i;

	for(i = 0; i < 100000; i++) {
		if(bus_space_read8(&softc->space, SB_RSTATUS) & 0x80) {
			return bus_space_read8(&softc->space, SB_READ);
		}
	}
	return -1;
}

static int sb_reset(struct sb_softc* softc) {
	volatile int i;

	bus_space_write8(&softc->space, SB_RESET, 1);
	for(i = 0; i < 10000; i++) {
	}
	bus_space_write8(&softc->space, SB_RESET, 0);
	return sb_dsp_read(softc) == 0xaa ? 0 : -1;
}

static int sb_audio_open(struct audio* audio) {
	struct sb_softc* softc = audio->device->softc;

	if(sb_dsp_write(softc, SB_CMD_SPEAKER_ON) != 0) return EIO;
	return 0;
}

static int sb_audio_halt(struct audio* audio) {
	struct sb_softc* softc = audio->device->softc;

	sb_dsp_write(softc, SB_CMD_HALT_DMA8);
	dma_mask(&softc->dma_chan);
	return 0;
}

static int sb_audio_close(struct audio* audio) {
	struct sb_softc* softc = audio->device->softc;

	sb_audio_halt(audio);
	if(sb_dsp_write(softc, SB_CMD_SPEAKER_OFF) != 0) return EIO;
	return 0;
}

static int sb_audio_set_params(struct audio* audio, struct audio_params* params) {
	struct sb_softc* softc = audio->device->softc;

	params->format = AUDIO_FORMAT_U8;
	if(params->channels < 1) params->channels = 1;
	if(params->channels > 2) params->channels = 2;
	if(softc->version_major < 4) params->channels = 1;
	if(params->rate < 4000) params->rate = 4000;
	if(params->rate > 44100) params->rate = 44100;

	return 0;
}

static int sb_audio_start(struct audio* audio, unsigned char* data, unsigned int len, const struct audio_params* params) {
	struct sb_softc* softc = audio->device->softc;

	if(params->format != AUDIO_FORMAT_U8 || params->channels < 1 || params->channels > 2) return EINVAL;
	if(params->rate < 4000 || params->rate > 44100) return EINVAL;
	if(len == 0 || len > SB_DMA_BUFSIZE) return EINVAL;

	memcpy(softc->dma_buf, data, len);

	if(softc->version_major >= 4) {

		if(sb_dsp_write(softc, SB_CMD_OUT_RATE) != 0) return EIO;
		if(sb_dsp_write(softc, (unsigned char)(params->rate >> 8)) != 0) return EIO;
		if(sb_dsp_write(softc, (unsigned char)params->rate) != 0) return EIO;
	} else {
		unsigned int divisor = (1000000 + params->rate / 2) / params->rate;

		if(sb_dsp_write(softc, SB_CMD_TIME_CONST) != 0) return EIO;
		if(sb_dsp_write(softc, (unsigned char)(256 - divisor)) != 0) return EIO;
	}

	if(dma_setup(&softc->dma_chan, (unsigned int)softc->dma_buf, (int)len, DMA_TO_DEVICE) != 0) return EIO;

	if(softc->version_major >= 4) {
		if(sb_dsp_write(softc, SB_CMD_DMA8_OUT16) != 0) return EIO;
		if(sb_dsp_write(softc, params->channels == 2 ? 0x20 : 0x00) != 0) return EIO;
	} else {
		if(params->channels != 1) return EINVAL;
		if(sb_dsp_write(softc, SB_CMD_DMA8_OUT) != 0) return EIO;
	}
	{
		unsigned int dsp_len = softc->version_major >= 4 ? len / params->channels : len;

		if(sb_dsp_write(softc, (dsp_len - 1) & 0xff) != 0) return EIO;
		if(sb_dsp_write(softc, ((dsp_len - 1) >> 8) & 0xff) != 0) return EIO;
	}

	return 0;
}

static const struct audio_ops sb_audio_ops = {
    sb_audio_open,
    sb_audio_close,
    sb_audio_start,
    sb_audio_halt,
    sb_audio_set_params,
    AUDIO_FORMAT_U8,
    AUDIO_CAP_MULTI};

static void sb_intr(unsigned int vector, struct iregs* iregs, void* arg) {
	struct device*	 self  = arg;
	struct sb_softc* softc = self->softc;

	(void)vector;
	(void)iregs;

	bus_space_read8(&softc->space, SB_RSTATUS);
	audio_done(&softc->audio);
}

static int sb_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int sb_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct sb_softc* softc;
	paddr_t		 loc[DEVICE_LOCATOR_COUNT];
	unsigned int	 phys;
	int		 i;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;
	memset(softc, 0, sizeof(*softc));

	for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) loc[i] = args->locators[i];
	if(loc[DEVICE_LOCATOR_PORT] == DEVICE_LOCATOR_UNSET) loc[DEVICE_LOCATOR_PORT] = 0x220;
	bus_space_init(&softc->space, loc);
	softc->irq = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_IRQ], 5);
	softc->dma = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_DMA], 1);
	if(dma_acquire(&isadma_transport, softc->dma, &softc->dma_chan) != 0) goto fail;

	if(sb_reset(softc) != 0) goto fail;

	/* reset... */
	bus_space_write8(&softc->space, SB_MIXER_ADDR, 0);
	bus_space_write8(&softc->space, SB_MIXER_DATA, 0);

	if(sb_dsp_write(softc, SB_CMD_VERSION) != 0) goto fail;
	softc->version_major = sb_dsp_read(softc);
	softc->version_minor = sb_dsp_read(softc);
	if(softc->version_major < 0 || softc->version_minor < 0) goto fail;

	softc->vector = _intr_vector(softc->irq);
	if(softc->vector < 0) goto fail;

	softc->dma_raw = malloc(SB_DMA_BUFSIZE * 2);
	if(softc->dma_raw == NULL) goto fail;
	phys	       = ((unsigned int)softc->dma_raw + SB_DMA_BUFSIZE - 1) & ~(SB_DMA_BUFSIZE - 1);
	softc->dma_buf = (unsigned char*)phys;
	if(phys + SB_DMA_BUFSIZE > 0x1000000) goto fail; /* max address ISA DMA can do */

	if(audiodev_init(self, &sb_audio_ops) == DEVICE_ERROR) goto fail;

	snprintf(self->desc, sizeof(self->desc), "Sound Blaster DSP %d.%d",
		 softc->version_major, softc->version_minor);
	return 0;

fail:
	dma_release(&softc->dma_chan);
	free(softc->dma_raw);
	free(softc);
	self->softc = NULL;
	return -1;
}

static void sb_enable_ints(struct device* self) {
	struct sb_softc* softc = self->softc;

	intr_register(softc->vector, sb_intr, self);
	intr_enable(softc->vector);
}

static void sb_detach(struct device* self) {
	struct sb_softc* softc = self->softc;

	audiodev_detach(&softc->audio);
	dma_mask(&softc->dma_chan);
	dma_release(&softc->dma_chan);
	free(softc->dma_raw);
	free(softc);
}

struct device_driver sb_driver = {
    "sb",
    sb_match,
    sb_attach,
    sb_enable_ints,
    sb_detach,
    NULL};
