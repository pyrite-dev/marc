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
#include <stdio.h>

struct sb_softc {
	struct audio audio;

	bus_space_t	   space;
	int		   irq;
	int		   dma;
	struct dma_channel dma_chan;
	struct dma_channel dma16_chan;
	int		   have_dma16;
	int		   playing16;
	int		   running;
	int		   queued;
	int		   fill_idx;
	int		   play_idx;
	unsigned int	   block_len;
	unsigned int	   rate;
	unsigned int	   format;
	unsigned int	   channels;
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

	if(softc->playing16) {
		sb_dsp_write(softc, SB_CMD_HALT_DMA16);
		sb_dsp_write(softc, SB_CMD_EXIT_AUTO16);
		dma_mask(&softc->dma16_chan);
		softc->playing16 = 0;
	} else {
		sb_dsp_write(softc, SB_CMD_HALT_DMA8);
		if(softc->version_major >= 2) sb_dsp_write(softc, SB_CMD_EXIT_AUTO8);
		dma_mask(&softc->dma_chan);
	}
	softc->running	= 0;
	softc->queued	= 0;
	softc->fill_idx = 0;
	softc->play_idx = 0;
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

	if(params->channels < 1) params->channels = 1;
	if(params->channels > 2) params->channels = 2;
	if(softc->version_major < 4) params->channels = 1;

	return 0;
}

static unsigned char sb_silence(struct sb_softc* softc) {
	return softc->format == AUDIO_FORMAT_S16LE ? 0 : 0x80;
}

static int sb_start_stream(struct sb_softc* softc) {
	unsigned int samples;
	unsigned int rate;

	rate = softc->rate;
	if(softc->version_major < 4 && softc->channels == 2 && rate > 22050) rate /= 2;

	if(softc->version_major >= 4) {
		if(sb_dsp_write(softc, SB_CMD_OUT_RATE) != 0) return EIO;
		if(sb_dsp_write(softc, (unsigned char)(rate >> 8)) != 0) return EIO;
		if(sb_dsp_write(softc, (unsigned char)rate) != 0) return EIO;
	} else {
		unsigned int divisor = (1000000 + rate / 2) / rate;

		if(sb_dsp_write(softc, SB_CMD_TIME_CONST) != 0) return EIO;
		if(sb_dsp_write(softc, (unsigned char)(256 - divisor)) != 0) return EIO;
	}

	samples = softc->block_len / (softc->format == AUDIO_FORMAT_S16LE ? 2 : 1);

	if(softc->format == AUDIO_FORMAT_S16LE) {
		if(dma_setup(&softc->dma16_chan, (unsigned int)softc->dma_buf,
			     (int)softc->block_len * 2, DMA_TO_DEVICE, DMA_AUTOINIT) != 0)
			return EIO;
		softc->playing16 = 1;
		if(sb_dsp_write(softc, SB_CMD_DMA16_AUTO) != 0) return EIO;
		/* mode: bit5 stereo, bit4 signed */
		if(sb_dsp_write(softc, softc->channels == 2 ? 0x30 : 0x10) != 0) return EIO;
	} else if(softc->version_major >= 4) {
		if(dma_setup(&softc->dma_chan, (unsigned int)softc->dma_buf,
			     (int)softc->block_len * 2, DMA_TO_DEVICE, DMA_AUTOINIT) != 0)
			return EIO;
		softc->playing16 = 0;
		if(sb_dsp_write(softc, SB_CMD_DMA8_AUTO) != 0) return EIO;
		if(sb_dsp_write(softc, softc->channels == 2 ? 0x20 : 0x00) != 0) return EIO;
	} else if(softc->version_major >= 2) {
		if(dma_setup(&softc->dma_chan, (unsigned int)softc->dma_buf,
			     (int)softc->block_len * 2, DMA_TO_DEVICE, DMA_AUTOINIT) != 0)
			return EIO;
		softc->playing16 = 0;
		if(sb_dsp_write(softc, SB_CMD_BLOCK_SIZE) != 0) return EIO;
		if(sb_dsp_write(softc, (samples - 1) & 0xff) != 0) return EIO;
		if(sb_dsp_write(softc, ((samples - 1) >> 8) & 0xff) != 0) return EIO;
		if(sb_dsp_write(softc, SB_CMD_DMA8_LOOP) != 0) return EIO;
		return 0;
	} else {
		/* DSP 1.x has no auto-init, halves play back to back */
		softc->playing16 = 0;
		if(dma_setup(&softc->dma_chan,
			     (unsigned int)softc->dma_buf + softc->play_idx * softc->block_len,
			     (int)softc->block_len, DMA_TO_DEVICE, 0) != 0)
			return EIO;
		if(sb_dsp_write(softc, SB_CMD_DMA8_OUT) != 0) return EIO;
	}
	if(sb_dsp_write(softc, (samples - 1) & 0xff) != 0) return EIO;
	if(sb_dsp_write(softc, ((samples - 1) >> 8) & 0xff) != 0) return EIO;
	return 0;
}

static int sb_audio_start(struct audio* audio, unsigned char* data, unsigned int len, const struct audio_params* params) {
	struct sb_softc* softc = audio->device->softc;
	unsigned int	 out_len;
	unsigned char*	 half;
	int		 error;

	if((params->format != AUDIO_FORMAT_U8 && params->format != AUDIO_FORMAT_S16LE) ||
	   params->channels < 1 || params->channels > 2) return EINVAL;
	if(params->format == AUDIO_FORMAT_S16LE &&
	   (softc->version_major < 4 || !softc->have_dma16)) return EINVAL;
	if(params->rate < 4000 || params->rate > 44100) return EINVAL;
	if(len == 0 || len > SB_DMA_BUFSIZE) return EINVAL;
	if(softc->queued >= 2) return EIO;

	out_len = len;
	if(softc->version_major < 4 && params->channels == 2)
		out_len = len / 2 / (params->rate > 22050 ? 2 : 1);

	if(softc->queued > 0 && (softc->rate != params->rate || softc->format != params->format ||
				 softc->channels != params->channels || softc->block_len != out_len))
		return EINVAL;
	softc->rate	 = params->rate;
	softc->format	 = params->format;
	softc->channels	 = params->channels;
	softc->block_len = out_len;

	half = softc->dma_buf + softc->fill_idx * out_len;

	/* older than SB16: downmix stereo U8 to mono, decimate above 22050 */
	if(softc->version_major < 4 && params->channels == 2) {
		unsigned int step = params->rate > 22050 ? 2 : 1;
		unsigned int i;

		for(i = 0; i < out_len; i++) {
			unsigned int sum = 0;
			unsigned int j;

			for(j = 0; j < step; j++) sum += data[(i * step + j) * 2] + data[(i * step + j) * 2 + 1];
			half[i] = (unsigned char)(sum / (step * 2));
		}
	} else {
		memcpy(half, data, len);
	}

	softc->fill_idx ^= 1;
	softc->queued++;

	if(!softc->running && (softc->queued == 2 || softc->version_major < 2)) {
		softc->play_idx = (softc->fill_idx + 2 - softc->queued) % 2;
		error		= sb_start_stream(softc);
		if(error != 0) {
			sb_audio_halt(audio);
			return error;
		}
		softc->running = 1;
	}
	return 0;
}

static const struct audio_ops sb_audio_ops = {
    sb_audio_open,
    sb_audio_close,
    sb_audio_start,
    sb_audio_halt,
    sb_audio_set_params,
    AUDIO_FORMAT_U8 | AUDIO_FORMAT_S16LE,
    AUDIO_CAP_MULTI};

static void sb_intr(unsigned int vector, struct iregs* iregs, void* arg) {
	struct device*	 self  = arg;
	struct sb_softc* softc = self->softc;

	(void)vector;
	(void)iregs;

	if(softc->playing16)
		bus_space_read8(&softc->space, SB_ACK16);
	else
		bus_space_read8(&softc->space, SB_RSTATUS);
	if(!softc->running) return;

	memset(softc->dma_buf + softc->play_idx * softc->block_len, sb_silence(softc), softc->block_len);
	softc->play_idx ^= 1;
	if(softc->queued > 0) softc->queued--;

	if(softc->version_major < 2) {
		if(softc->queued > 0) {
			if(dma_setup(&softc->dma_chan,
				     (unsigned int)softc->dma_buf + softc->play_idx * softc->block_len,
				     (int)softc->block_len, DMA_TO_DEVICE, 0) == 0 &&
			   sb_dsp_write(softc, SB_CMD_DMA8_OUT) == 0 &&
			   sb_dsp_write(softc, (softc->block_len - 1) & 0xff) == 0 &&
			   sb_dsp_write(softc, ((softc->block_len - 1) >> 8) & 0xff) == 0) {
				audio_done(&softc->audio);
				return;
			}
		}
		softc->running = 0;
	}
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

	/* convension... */
	softc->have_dma16 = 0;
	if(softc->version_major >= 4) {
		int ch;

		for(ch = 5; ch <= 7 && !softc->have_dma16; ch++)
			softc->have_dma16 = dma_acquire(&isadma_transport, ch, &softc->dma16_chan) == 0;
	}

	softc->vector = _intr_vector(softc->irq);
	if(softc->vector < 0) goto fail;

	softc->dma_raw = malloc(SB_DMA_BUFSIZE * 4);
	if(softc->dma_raw == NULL) goto fail;
	phys	       = ((unsigned int)softc->dma_raw + SB_DMA_BUFSIZE * 2 - 1) & ~(SB_DMA_BUFSIZE * 2 - 1);
	softc->dma_buf = (unsigned char*)phys;
	if(phys + SB_DMA_BUFSIZE * 2 > 0x1000000) goto fail; /* max address ISA DMA can do */

	if(audiodev_init(self, &sb_audio_ops) == DEVICE_ERROR) goto fail;
	if(!softc->have_dma16) softc->audio.formats &= ~AUDIO_FORMAT_S16LE;

	snprintf(self->desc, sizeof(self->desc), "Sound Blaster DSP %d.%d",
		 softc->version_major, softc->version_minor);
	return 0;

fail:
	if(softc->have_dma16) dma_release(&softc->dma16_chan);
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
	if(softc->have_dma16) {
		dma_mask(&softc->dma16_chan);
		dma_release(&softc->dma16_chan);
	}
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
