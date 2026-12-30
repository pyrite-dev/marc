#include <sys/audiodev.h>
#include <sys/audio.h>
#include <sys/cdev.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/major.h>
#include <sys/proc.h>
#include <sys/select.h>
#include <sys/soundcard.h>
#include <sys/uio.h>

#include <string.h>

static struct audio* audiodev_lookup(dev_t dev) {
	struct device* device;
	struct audio*  audio;

	device = cdev_lookup_device(dev);
	if(device == NULL) return NULL;

	audio = (struct audio*)device->softc;
	if(audio == NULL || (audio->dev != dev && audio->mixer_dev != dev)) return NULL;

	return audio;
}

static struct audio_vchan* vchan_find(struct audio* audio, pid_t pid) {
	int i;

	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		if(audio->vchans[i].used && audio->vchans[i].pid == pid) return &audio->vchans[i];
	}
	return NULL;
}

static int vchan_count(struct audio* audio) {
	int i;
	int n;

	n = 0;
	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		if(audio->vchans[i].used) n++;
	}
	return n;
}

static unsigned int vchan_frame_size(struct audio_vchan* vchan) {
	return vchan->params.channels * (vchan->params.format == AUDIO_FORMAT_U8 ? 1 : 2);
}

static unsigned int audio_output_format(struct audio* audio) {
	if(audio->formats & AUDIO_FORMAT_S16LE) return AUDIO_FORMAT_S16LE;
	if(audio->formats & AUDIO_FORMAT_S16BE) return AUDIO_FORMAT_S16BE;
	return AUDIO_FORMAT_U8;
}

static int vchan_sample(struct audio_vchan* vchan, unsigned int frame, unsigned int ch) {
	unsigned int pos;

	if(vchan->params.channels == 1) ch = 0;
	if(vchan->params.format != AUDIO_FORMAT_U8) {
		int value;
		int lo;
		int hi;

		pos = (frame * vchan->params.channels + ch) * 2;
		if(pos + 1 >= vchan->count) return 0;
		lo    = vchan->ring[(vchan->head + pos) % AUDIO_RING_SIZE];
		hi    = vchan->ring[(vchan->head + pos + 1) % AUDIO_RING_SIZE];
		value = vchan->params.format == AUDIO_FORMAT_S16BE ? (lo << 8) | hi : lo | (hi << 8);
		if(value >= 32768) value -= 65536;
		return value;
	}
	pos = frame * vchan->params.channels + ch;
	if(pos >= vchan->count) return 0;
	return ((int)vchan->ring[(vchan->head + pos) % AUDIO_RING_SIZE] - 128) << 8;
}

static unsigned int audio_prepare(struct audio* audio, unsigned int* gen, unsigned int* slot, int force, unsigned int cushion) {
	unsigned int frames;
	unsigned int f;
	unsigned int steps[AUDIO_MAX_VCHAN];
	int	     i;
	int	     ready;
	unsigned int out_format;
	int	     s16;

	if(audio->inflight >= 2) return 0;

	out_format = audio_output_format(audio);
	s16	   = out_format != AUDIO_FORMAT_U8;
	frames	   = AUDIO_CHUNK_SIZE / (s16 ? 4 : 2);
	ready	   = 0;
	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		struct audio_vchan* vchan = &audio->vchans[i];
		unsigned int	    need;

		if(!vchan->used || vchan->count == 0) continue;
		need = frames * vchan->params.rate / AUDIO_MIX_RATE * vchan_frame_size(vchan);
		if(vchan->count >= need * cushion || vchan->count >= AUDIO_RING_SIZE / 2) ready = 1;
	}
	if(!ready && !force) return 0;

	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		struct audio_vchan* vchan = &audio->vchans[i];

		steps[i] = ((vchan->params.rate / AUDIO_MIX_RATE) << 16) +
			   (((vchan->params.rate % AUDIO_MIX_RATE) << 16) / AUDIO_MIX_RATE);
	}

	*slot			 = audio->chunk_next;
	audio->chunk_mask[*slot] = 0;
	for(f = 0; f < frames; f++) {
		int left;
		int right;

		left = right = 0;
		for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
			struct audio_vchan* vchan = &audio->vchans[i];
			unsigned int	    frame;
			unsigned int	    frac;
			int		    l0;
			int		    l1;
			int		    r0;
			int		    r1;

			if(!vchan->used || vchan->count == 0) continue;
			frame = vchan->phase >> 16;
			frac  = vchan->phase & 0xffff;
			if(frame * vchan_frame_size(vchan) >= vchan->count) continue;
			audio->chunk_mask[*slot] |= 1u << i;
			l0 = vchan_sample(vchan, frame, 0);
			l1 = vchan_sample(vchan, frame + 1, 0);
			r0 = vchan_sample(vchan, frame, 1);
			r1 = vchan_sample(vchan, frame + 1, 1);
			left += l0 + ((l1 - l0) * (int)(frac >> 8) >> 8);
			right += r0 + ((r1 - r0) * (int)(frac >> 8) >> 8);
		}
		left  = left * audio->volume_l / 100;
		right = right * audio->volume_r / 100;
		if(left > 32767) left = 32767;
		if(left < -32768) left = -32768;
		if(right > 32767) right = 32767;
		if(right < -32768) right = -32768;
		if(out_format == AUDIO_FORMAT_S16BE) {
			audio->chunk[*slot][f * 4]     = (unsigned char)((left >> 8) & 0xff);
			audio->chunk[*slot][f * 4 + 1] = (unsigned char)(left & 0xff);
			audio->chunk[*slot][f * 4 + 2] = (unsigned char)((right >> 8) & 0xff);
			audio->chunk[*slot][f * 4 + 3] = (unsigned char)(right & 0xff);
		} else if(s16) {
			audio->chunk[*slot][f * 4]     = (unsigned char)(left & 0xff);
			audio->chunk[*slot][f * 4 + 1] = (unsigned char)((left >> 8) & 0xff);
			audio->chunk[*slot][f * 4 + 2] = (unsigned char)(right & 0xff);
			audio->chunk[*slot][f * 4 + 3] = (unsigned char)((right >> 8) & 0xff);
		} else {
			audio->chunk[*slot][f * 2]     = (unsigned char)((left >> 8) + 128);
			audio->chunk[*slot][f * 2 + 1] = (unsigned char)((right >> 8) + 128);
		}

		for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
			struct audio_vchan* vchan = &audio->vchans[i];

			if(!vchan->used || vchan->count == 0) continue;
			vchan->phase += steps[i];
		}
	}

	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		struct audio_vchan* vchan = &audio->vchans[i];
		unsigned int	    bytes;

		if(!vchan->used) continue;
		bytes = (vchan->phase >> 16) * vchan_frame_size(vchan);
		vchan->phase &= 0xffff;
		if(bytes > vchan->count) bytes = force ? vchan->count : vchan->count - vchan->count % vchan_frame_size(vchan);
		vchan->head = (vchan->head + bytes) % AUDIO_RING_SIZE;
		vchan->count -= bytes;
		vchan->played += bytes;
		if(vchan->count == 0) vchan->phase = 0;
	}

	audio->chunk_gen[*slot] = audio->generation;
	audio->chunk_next ^= 1;
	audio->inflight++;
	*gen = audio->generation;

	return AUDIO_CHUNK_SIZE;
}

static int audio_start_prepared(struct audio* audio, unsigned int gen, unsigned int slot) {
	struct audio_params params;
	intr_flags_t	    irq;
	int		    error;
	int		    i;

	params.rate	= AUDIO_MIX_RATE;
	params.format	= audio_output_format(audio);
	params.channels = 2;

	irq = spinlock_lock_irqsave(&audio->start_lock);
	spinlock_lock(&audio->lock);
	if(audio->inflight == 0 || audio->chunk_gen[slot] != gen || audio->generation != gen) {
		spinlock_unlock(&audio->lock);
		spinlock_unlock_irqrestore(&audio->start_lock, irq);
		return 0;
	}
	spinlock_unlock(&audio->lock);

	error = audio->ops->start(audio, audio->chunk[slot], AUDIO_CHUNK_SIZE, &params);
	if(error != 0) {
		spinlock_lock(&audio->lock);
		if(audio->generation == gen) {
			for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
				if((audio->chunk_mask[0] | audio->chunk_mask[1]) & (1u << i))
					audio->vchans[i].error = error;
			}
			audio->inflight	     = 0;
			audio->chunk_mask[0] = 0;
			audio->chunk_mask[1] = 0;
			waiter_wakeup(&audio->wait);
			selwakeup(&audio->sel_write);
		}
		spinlock_unlock(&audio->lock);
		if(audio->ops->halt != NULL) audio->ops->halt(audio);
	}
	spinlock_unlock_irqrestore(&audio->start_lock, irq);
	return error;
}

static void audio_pump_locked(struct audio* audio, int force, unsigned int cushion) {
	intr_flags_t irq;
	int	     idle;

	irq  = spinlock_lock_irqsave(&audio->lock);
	idle = audio->inflight == 0;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	while(1) {
		intr_flags_t irq;
		unsigned int n;
		unsigned int gen;
		unsigned int slot;

		irq = spinlock_lock_irqsave(&audio->lock);
		n   = audio_prepare(audio, &gen, &slot, force, cushion);
		spinlock_unlock_irqrestore(&audio->lock, irq);
		if(n == 0) break;
		cushion = 1;
		if(audio_start_prepared(audio, gen, slot) != 0) return;
	}

	if(idle && !force) {
		intr_flags_t irq;
		unsigned int n;
		unsigned int gen;
		unsigned int slot;
		int	     lone;

		irq  = spinlock_lock_irqsave(&audio->lock);
		lone = audio->inflight == 1;
		n    = lone ? audio_prepare(audio, &gen, &slot, 1, 1) : 0;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		if(n > 0) audio_start_prepared(audio, gen, slot);
	}
}

static void audio_pump(struct audio* audio, int force, unsigned int cushion) {
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&audio->pump_lock);
	audio_pump_locked(audio, force, cushion);
	spinlock_unlock_irqrestore(&audio->pump_lock, irq);
}

static void audio_kick(struct audio* audio) {
	intr_flags_t irq;
	unsigned int cushion;

	irq	= spinlock_lock_irqsave(&audio->lock);
	cushion = audio->inflight == 0 ? 2 : 1;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	audio_pump(audio, 0, cushion);
}

void audio_done(struct audio* audio) {
	intr_flags_t irq;
	unsigned int slot;

	irq = spinlock_lock_irqsave(&audio->lock);
	if(audio->inflight == 0) {
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return;
	}
	slot			= (audio->chunk_next + 2 - audio->inflight) % 2;
	audio->chunk_mask[slot] = 0;
	audio->inflight--;
	waiter_wakeup(&audio->wait);
	selwakeup(&audio->sel_write);
	spinlock_unlock_irqrestore(&audio->lock, irq);

	audio_pump(audio, 0, 1);

	irq = spinlock_lock_irqsave(&audio->start_lock);
	spinlock_lock(&audio->lock);
	if(audio->inflight == 0 && audio->ops->halt != NULL) {
		spinlock_unlock(&audio->lock);
		audio->ops->halt(audio);
	} else {
		spinlock_unlock(&audio->lock);
	}
	spinlock_unlock_irqrestore(&audio->start_lock, irq);
}

static int vchan_drain(struct audio* audio, struct audio_vchan* vchan) {
	intr_flags_t irq;
	int	     error;
	int	     index;

	index = (int)(vchan - audio->vchans);
	error = 0;
	irq   = spinlock_lock_irqsave(&audio->lock);
	while(vchan->count > 0 ||
	      ((audio->chunk_mask[0] | audio->chunk_mask[1]) & (1u << index))) {
		if(vchan->error != 0) {
			error = vchan->error;
			break;
		}
		if(audio->inflight < 2 && (vchan->count > 0 || audio->inflight == 1)) {
			spinlock_unlock_irqrestore(&audio->lock, irq);
			audio_pump(audio, 1, 1);
			irq = spinlock_lock_irqsave(&audio->lock);
			continue;
		}
		waiter_sleep(&audio->wait, &audio->lock, irq);
		if(signal_pending_eintr(proc_current())) {
			error = EINTR;
			break;
		}
		if(!vchan->used) break;
	}
	spinlock_unlock_irqrestore(&audio->lock, irq);

	return error;
}

static void vchan_reset(struct audio_vchan* vchan) {
	vchan->head   = vchan->tail;
	vchan->count  = 0;
	vchan->phase  = 0;
	vchan->error  = 0;
	vchan->played = 0;
}

static void vchan_release(struct audio* audio, struct audio_vchan* vchan) {
	intr_flags_t irq;
	int	     last;

	last = 0;
	irq  = spinlock_lock_irqsave(&audio->lock);
	vchan->busy--;
	if(vchan->used && vchan->refs == 0 && vchan->busy == 0) {
		last	    = vchan_count(audio) == 1;
		vchan->used = 0;
		vchan_reset(vchan);
		waiter_wakeup(&audio->wait);
		selwakeup(&audio->sel_write);
	}
	spinlock_unlock_irqrestore(&audio->lock, irq);

	if(last) {
		irq = spinlock_lock_irqsave(&audio->pump_lock);
		spinlock_lock(&audio->lock);
		audio->inflight	     = 0;
		audio->chunk_mask[0] = 0;
		audio->chunk_mask[1] = 0;
		spinlock_unlock(&audio->lock);
		if(audio->ops->close != NULL) audio->ops->close(audio);
		spinlock_unlock_irqrestore(&audio->pump_lock, irq);
	}
}

static void vchan_reap_dead(struct audio* audio) {
	int i;

	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		struct audio_vchan* vchan = &audio->vchans[i];

		if(vchan->used && vchan->busy == 0 && !proc_alive(vchan->pid)) {
			vchan->used = 0;
			vchan_reset(vchan);
		}
	}
}

static struct audio_vchan* vchan_attach(struct audio* audio, int* created) {
	struct audio_vchan* vchan;
	intr_flags_t	    irq;
	pid_t		    pid;
	int		    i;

	pid   = proc_current()->pid;
	irq   = spinlock_lock_irqsave(&audio->lock);
	vchan = vchan_find(audio, pid);
	if(vchan != NULL) {
		vchan->busy++;
		*created = 0;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return vchan;
	}
	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		if(!audio->vchans[i].used) break;
	}
	if(i == AUDIO_MAX_VCHAN) {
		vchan_reap_dead(audio);
		for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
			if(!audio->vchans[i].used) break;
		}
	}
	if(i == AUDIO_MAX_VCHAN) {
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return NULL;
	}
	vchan = &audio->vchans[i];
	memset(vchan, 0, sizeof(*vchan));
	vchan->used	       = 1;
	vchan->refs	       = 1;
	vchan->busy	       = 1;
	vchan->pid	       = pid;
	vchan->params.rate     = 8000;
	vchan->params.format   = AUDIO_FORMAT_U8;
	vchan->params.channels = 1;
	*created	       = vchan_count(audio) == 1;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	return vchan;
}

static int audiodev_open(dev_t dev, int flags, int mode) {
	struct audio*	    audio;
	struct audio_vchan* vchan;
	intr_flags_t	    irq;
	int		    created;
	int		    error;

	(void)mode;
	audio = audiodev_lookup(dev);
	if(audio == NULL) return ENXIO;
	if(dev == audio->mixer_dev) return 0;
	if((flags & O_ACCMODE) == O_RDONLY) return 0;

	vchan = vchan_attach(audio, &created);
	if(vchan == NULL) return EBUSY;

	if(!created) {
		irq = spinlock_lock_irqsave(&audio->lock);
		vchan->refs++;
		spinlock_unlock_irqrestore(&audio->lock, irq);
	}

	if(created && audio->ops->open != NULL) {
		error = audio->ops->open(audio);
		if(error != 0) {
			irq = spinlock_lock_irqsave(&audio->lock);
			vchan->refs--;
			spinlock_unlock_irqrestore(&audio->lock, irq);
			vchan_release(audio, vchan);
			return error;
		}
	}

	vchan_release(audio, vchan);
	return 0;
}

static int audiodev_close(dev_t dev, int flags, int mode) {
	struct audio*	    audio;
	struct audio_vchan* vchan;
	proc_t*		    proc;
	intr_flags_t	    irq;
	int		    last;
	int		    reaped;

	(void)mode;
	audio = audiodev_lookup(dev);
	if(audio == NULL) return ENXIO;
	if(dev == audio->mixer_dev) return 0;
	if((flags & O_ACCMODE) == O_RDONLY) return 0;

	irq   = spinlock_lock_irqsave(&audio->lock);
	vchan = vchan_find(audio, proc_current()->pid);
	if(vchan == NULL) {
		for(proc = proc_current()->parent; proc != NULL && vchan == NULL; proc = proc->parent)
			vchan = vchan_find(audio, proc->pid);
	}
	reaped = 0;
	if(vchan == NULL) {
		int before = vchan_count(audio);

		vchan_reap_dead(audio);
		reaped = before > 0 && vchan_count(audio) == 0;
	}
	last = vchan != NULL && vchan->refs <= 1;
	if(vchan != NULL) vchan->busy++;
	spinlock_unlock_irqrestore(&audio->lock, irq);
	if(vchan == NULL) {
		if(reaped) {
			irq = spinlock_lock_irqsave(&audio->pump_lock);
			spinlock_lock(&audio->lock);
			audio->inflight	     = 0;
			audio->chunk_mask[0] = 0;
			audio->chunk_mask[1] = 0;
			spinlock_unlock(&audio->lock);
			if(audio->ops->close != NULL) audio->ops->close(audio);
			spinlock_unlock_irqrestore(&audio->pump_lock, irq);
		}
		return 0;
	}

	if(last && vchan_drain(audio, vchan) == EINTR) {
		irq = spinlock_lock_irqsave(&audio->lock);
		vchan_reset(vchan);
		spinlock_unlock_irqrestore(&audio->lock, irq);
	}

	irq = spinlock_lock_irqsave(&audio->lock);
	if(vchan->refs > 0) vchan->refs--;
	spinlock_unlock_irqrestore(&audio->lock, irq);
	vchan_release(audio, vchan);

	return 0;
}

static int audiodev_read(dev_t dev, struct uio* uio, int flags) {
	(void)dev;
	(void)uio;
	(void)flags;
	return EINVAL;
}

static int audiodev_write(dev_t dev, struct uio* uio, int flags) {
	struct audio*	    audio;
	struct audio_vchan* vchan;
	unsigned char	    buf[512];
	size_t		    total;
	int		    error;
	int		    created;

	audio = audiodev_lookup(dev);
	if(audio == NULL || dev == audio->mixer_dev) return ENXIO;

	vchan = vchan_attach(audio, &created);
	if(vchan == NULL) return EBUSY;
	if(created && audio->ops->open != NULL) audio->ops->open(audio);

	total = uio->uio_resid;
	error = 0;

	while(uio->uio_resid > 0) {
		intr_flags_t irq;
		unsigned int space;
		unsigned int n;
		unsigned int copied;
		size_t	     before;
		unsigned int first;

		irq = spinlock_lock_irqsave(&audio->lock);
		if(audio->dev == DEVICE_ERROR || !vchan->used) {
			spinlock_unlock_irqrestore(&audio->lock, irq);
			error = ENXIO;
			goto out;
		}
		while(AUDIO_RING_SIZE - vchan->count - vchan->reserved == 0) {
			if(flags & O_NONBLOCK) {
				spinlock_unlock_irqrestore(&audio->lock, irq);
				error = EWOULDBLOCK;
				goto out;
			}
			waiter_sleep(&audio->wait, &audio->lock, irq);
			if(signal_pending_eintr(proc_current())) {
				spinlock_unlock_irqrestore(&audio->lock, irq);
				error = EINTR;
				goto out;
			}
			if(!vchan->used) {
				spinlock_unlock_irqrestore(&audio->lock, irq);
				error = ENXIO;
				goto out;
			}
		}
		if(vchan->error != 0) {
			error = vchan->error;
			spinlock_unlock_irqrestore(&audio->lock, irq);
			goto out;
		}
		space = AUDIO_RING_SIZE - vchan->count - vchan->reserved;
		n     = sizeof(buf);
		if(n > space) n = space;
		if(n > uio->uio_resid) n = (unsigned int)uio->uio_resid;
		vchan->reserved += n;
		spinlock_unlock_irqrestore(&audio->lock, irq);

		before = uio->uio_resid;
		error  = uiomove(buf, n, uio);
		copied = (unsigned int)(before - uio->uio_resid);

		irq = spinlock_lock_irqsave(&audio->lock);
		vchan->reserved -= n;
		if(copied > 0 && vchan->used) {
			first = AUDIO_RING_SIZE - vchan->tail;
			if(first > copied) first = copied;
			memcpy(vchan->ring + vchan->tail, buf, first);
			if(copied > first) memcpy(vchan->ring, buf + first, copied - first);
			vchan->tail = (vchan->tail + copied) % AUDIO_RING_SIZE;
			vchan->count += copied;
		}
		if(copied < n) waiter_wakeup(&audio->wait);
		spinlock_unlock_irqrestore(&audio->lock, irq);
		if(copied > 0) audio_kick(audio);
		if(error != 0) break;
	}

out:
	vchan_release(audio, vchan);
	if(uio->uio_resid < total) return 0;
	return error;
}

static int audio_format_to_afmt(unsigned int format) {
	if(format == AUDIO_FORMAT_S16LE) return AFMT_S16_LE;
	if(format == AUDIO_FORMAT_S16BE) return AFMT_S16_BE;
	return AFMT_U8;
}

static unsigned int audio_afmt_to_format(int afmt) {
	if(afmt == AFMT_S16_LE) return AUDIO_FORMAT_S16LE;
	if(afmt == AFMT_S16_BE) return AUDIO_FORMAT_S16BE;
	return AUDIO_FORMAT_U8;
}

static int mixer_ioctl(struct audio* audio, unsigned long cmd, void* data) {
	intr_flags_t irq;
	int	     value;

	switch(cmd) {
	case SOUND_MIXER_READ_VOLUME:
	case SOUND_MIXER_READ_PCM:
		irq   = spinlock_lock_irqsave(&audio->lock);
		value = audio->volume_l | (audio->volume_r << 8);
		spinlock_unlock_irqrestore(&audio->lock, irq);
		*(int*)data = value;
		return 0;
	case SOUND_MIXER_WRITE_VOLUME:
	case SOUND_MIXER_WRITE_PCM:
		value		= *(int*)data;
		irq		= spinlock_lock_irqsave(&audio->lock);
		audio->volume_l = value & 0xff;
		audio->volume_r = (value >> 8) & 0xff;
		if(audio->volume_l > 100) audio->volume_l = 100;
		if(audio->volume_r > 100) audio->volume_r = 100;
		value = audio->volume_l | (audio->volume_r << 8);
		spinlock_unlock_irqrestore(&audio->lock, irq);
		*(int*)data = value;
		return 0;
	case SOUND_MIXER_READ_DEVMASK:
	case SOUND_MIXER_READ_STEREODEVS:
		*(int*)data = SOUND_MASK_VOLUME | SOUND_MASK_PCM;
		return 0;
	case SOUND_MIXER_READ_RECMASK:
	case SOUND_MIXER_READ_CAPS:
		*(int*)data = 0;
		return 0;
	default:
		return ENOTTY;
	}
}

static int audiodev_ioctl_vchan(struct audio* audio, struct audio_vchan* vchan, unsigned long cmd, void* data, int readonly) {
	struct audio_params params;
	audio_buf_info*	    info;
	count_info*	    count;
	intr_flags_t	    irq;
	unsigned int	    free_bytes;
	int		    value;
	int		    error;

	switch(cmd) {
	case SNDCTL_DSP_GETFMTS:
		*(int*)data = AFMT_U8 | AFMT_S16_LE | AFMT_S16_BE;
		return 0;
	case SNDCTL_DSP_GETCAPS:
		value = DSP_CAP_MULTI;
		if(audio->ops->caps & AUDIO_CAP_DUPLEX) value |= DSP_CAP_DUPLEX;
		if(audio->ops->caps & AUDIO_CAP_TRIGGER) value |= DSP_CAP_TRIGGER;
		if(audio->ops->caps & AUDIO_CAP_MMAP) value |= DSP_CAP_MMAP;
		*(int*)data = value;
		return 0;
	case SNDCTL_DSP_GETBLKSIZE:
		*(int*)data = AUDIO_CHUNK_SIZE;
		return 0;
	case SNDCTL_DSP_GETOSPACE:
		info	   = data;
		irq	   = spinlock_lock_irqsave(&audio->lock);
		free_bytes = AUDIO_RING_SIZE - vchan->count - vchan->reserved;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		info->fragments	 = (int)(free_bytes / AUDIO_CHUNK_SIZE);
		info->fragstotal = AUDIO_RING_SIZE / AUDIO_CHUNK_SIZE;
		info->fragsize	 = AUDIO_CHUNK_SIZE;
		info->bytes	 = (int)free_bytes;
		return 0;
	case SNDCTL_DSP_GETODELAY:
		irq   = spinlock_lock_irqsave(&audio->lock);
		value = (int)vchan->count;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		*(int*)data = value;
		return 0;
	case SNDCTL_DSP_GETOPTR:
		count	      = data;
		irq	      = spinlock_lock_irqsave(&audio->lock);
		count->bytes  = (int)vchan->played;
		count->blocks = (int)(vchan->played / AUDIO_CHUNK_SIZE);
		count->ptr    = (int)vchan->head;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return 0;
	case SNDCTL_DSP_POST:
		return 0;
	default:
		break;
	}

	if(readonly) return EBADF;

	switch(cmd) {
	case SNDCTL_DSP_RESET:
		irq = spinlock_lock_irqsave(&audio->lock);
		vchan_reset(vchan);
		waiter_wakeup(&audio->wait);
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return 0;
	case SNDCTL_DSP_SYNC:
		error = vchan_drain(audio, vchan);
		if(error == EINTR) {
			irq = spinlock_lock_irqsave(&audio->lock);
			vchan_reset(vchan);
			spinlock_unlock_irqrestore(&audio->lock, irq);
		}
		return error;
	case SNDCTL_DSP_SPEED:
	case SNDCTL_DSP_STEREO:
	case SNDCTL_DSP_CHANNELS:
	case SNDCTL_DSP_SETFMT:
		break;
	default:
		return ENOTTY;
	}

	irq    = spinlock_lock_irqsave(&audio->lock);
	params = vchan->params;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	value = *(int*)data;
	if(cmd == SNDCTL_DSP_SPEED) {
		if(value < 0) return EINVAL;
		if(value != 0) params.rate = (unsigned int)value;
		if(params.rate < AUDIO_MIN_RATE) params.rate = AUDIO_MIN_RATE;
		if(params.rate > AUDIO_MAX_RATE) params.rate = AUDIO_MAX_RATE;
	} else if(cmd == SNDCTL_DSP_STEREO) {
		params.channels = value != 0 ? 2 : 1;
	} else if(cmd == SNDCTL_DSP_CHANNELS) {
		if(value < 0) return EINVAL;
		if(value != 0) params.channels = (unsigned int)value;
	} else {
		if(value != AFMT_QUERY) params.format = audio_afmt_to_format(value);
	}

	if(audio->ops->set_params != NULL) {
		unsigned int rate   = params.rate;
		unsigned int format = params.format;

		error = audio->ops->set_params(audio, &params);
		if(error != 0) return error;
		params.rate   = rate;
		params.format = format;
	} else {
		irq    = spinlock_lock_irqsave(&audio->lock);
		params = vchan->params;
		spinlock_unlock_irqrestore(&audio->lock, irq);
	}

	irq	      = spinlock_lock_irqsave(&audio->lock);
	vchan->params = params;
	vchan->phase  = 0;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	if(cmd == SNDCTL_DSP_SPEED) *(int*)data = (int)params.rate;
	else if(cmd == SNDCTL_DSP_STEREO)
		*(int*)data = params.channels > 1 ? 1 : 0;
	else if(cmd == SNDCTL_DSP_CHANNELS)
		*(int*)data = (int)params.channels;
	else
		*(int*)data = audio_format_to_afmt(params.format);

	return 0;
}

static int audiodev_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct audio*	    audio;
	struct audio_vchan* vchan;
	intr_flags_t	    irq;
	int		    readonly;
	int		    created;
	int		    error;

	audio = audiodev_lookup(dev);
	if(audio == NULL) return ENXIO;
	if(dev == audio->mixer_dev) return mixer_ioctl(audio, cmd, data);
	readonly = (flags & O_ACCMODE) == O_RDONLY;

	if(readonly) {
		static struct audio_vchan dummy;

		irq   = spinlock_lock_irqsave(&audio->lock);
		vchan = vchan_find(audio, proc_current()->pid);
		spinlock_unlock_irqrestore(&audio->lock, irq);
		if(vchan == NULL) vchan = &dummy;
		return audiodev_ioctl_vchan(audio, vchan, cmd, data, readonly);
	}

	vchan = vchan_attach(audio, &created);
	if(vchan == NULL) return EBUSY;
	if(created && audio->ops->open != NULL) audio->ops->open(audio);
	error = audiodev_ioctl_vchan(audio, vchan, cmd, data, readonly);
	vchan_release(audio, vchan);
	return error;
}

static int audiodev_poll(dev_t dev, int events) {
	struct audio*	    audio;
	struct audio_vchan* vchan;
	intr_flags_t	    irq;
	int		    ready;

	audio = audiodev_lookup(dev);
	if(audio == NULL) return 0;

	ready = 0;
	irq   = spinlock_lock_irqsave(&audio->lock);
	vchan = vchan_find(audio, proc_current()->pid);
	if((events & SEL_WRITE) && (vchan == NULL || AUDIO_RING_SIZE - vchan->count - vchan->reserved > 0 || vchan->error != 0)) ready |= SEL_WRITE;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	return ready;
}

static struct selinfo* audiodev_selinfo(dev_t dev, int write) {
	struct audio* audio;

	audio = audiodev_lookup(dev);
	if(audio == NULL || !write) return NULL;

	return &audio->sel_write;
}

struct cdevsw audio_cdevsw = {
    audiodev_open,
    audiodev_close,
    audiodev_read,
    audiodev_write,
    audiodev_ioctl,
    audiodev_poll,
    audiodev_selinfo,
    NULL};

dev_t audiodev_init(struct device* device, const struct audio_ops* ops) {
	struct audio* audio = (struct audio*)device->softc;
	dev_t	      existing;
	const char*   name;
	int	      i;

	audio->device	      = device;
	audio->ops	      = ops;
	audio->formats	      = ops->formats;
	audio->inflight	      = 0;
	audio->volume_l	      = 100;
	audio->volume_r	      = 100;
	audio->chunk_next     = 0;
	audio->generation     = 0;
	audio->chunk_gen[0]   = 0;
	audio->chunk_gen[1]   = 0;
	audio->chunk_mask[0]  = 0;
	audio->chunk_mask[1]  = 0;
	audio->sel_write.proc = NULL;
	for(i = 0; i < AUDIO_MAX_VCHAN; i++) memset(&audio->vchans[i], 0, sizeof(audio->vchans[i]));
	spinlock_init(&audio->lock);
	spinlock_init(&audio->start_lock);
	spinlock_init(&audio->pump_lock);
	waiter_init(&audio->wait);

	name		 = cdev_find_device("dsp", &existing) != 0 ? "dsp" : "dsp%u";
	audio->dev	 = cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_AUDIO, DEVICE_MINOR_ANY), device, name);
	name		 = cdev_find_device("mixer", &existing) != 0 ? "mixer" : "mixer%u";
	audio->mixer_dev = cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_AUDIO, DEVICE_MINOR_ANY), device, name);

	return audio->dev;
}

void audiodev_detach(struct audio* audio) {
	intr_flags_t irq;
	int	     i;

	irq = spinlock_lock_irqsave(&audio->lock);
	audio->generation++;
	audio->inflight	     = 0;
	audio->chunk_mask[0] = 0;
	audio->chunk_mask[1] = 0;
	for(i = 0; i < AUDIO_MAX_VCHAN; i++) {
		audio->vchans[i].used = 0;
		vchan_reset(&audio->vchans[i]);
	}
	waiter_wakeup(&audio->wait);
	selwakeup(&audio->sel_write);
	spinlock_unlock_irqrestore(&audio->lock, irq);

	irq = spinlock_lock_irqsave(&audio->start_lock);
	if(audio->ops->halt != NULL) audio->ops->halt(audio);
	spinlock_unlock_irqrestore(&audio->start_lock, irq);

	cdev_unregister_device(audio->mixer_dev);
	cdev_unregister_device(audio->dev);
	audio->dev	 = DEVICE_ERROR;
	audio->mixer_dev = DEVICE_ERROR;
}
