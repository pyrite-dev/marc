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
	if(audio == NULL || audio->dev != dev) return NULL;

	return audio;
}

static unsigned int audio_prepare(struct audio* audio, unsigned int* gen) {
	unsigned int n;
	unsigned int first;

	if(audio->playing || audio->count == 0) return 0;

	n = audio->count;
	if(n > AUDIO_CHUNK_SIZE) n = AUDIO_CHUNK_SIZE;

	first = AUDIO_RING_SIZE - audio->head;
	if(first > n) first = n;
	memcpy(audio->chunk, audio->ring + audio->head, first);
	if(n > first) memcpy(audio->chunk + first, audio->ring, n - first);

	audio->head = (audio->head + n) % AUDIO_RING_SIZE;
	audio->count -= n;
	audio->chunk_len    = n;
	audio->chunk_params = audio->params;
	audio->chunk_gen    = audio->generation;
	audio->playing	    = 1;
	*gen		    = audio->generation;

	return n;
}

static void audio_start_prepared(struct audio* audio, unsigned int gen) {
	intr_flags_t irq;
	int	     error;

	irq = spinlock_lock_irqsave(&audio->start_lock);
	spinlock_lock(&audio->lock);
	if(!audio->playing || audio->chunk_gen != gen || audio->generation != gen) {
		spinlock_unlock(&audio->lock);
		spinlock_unlock_irqrestore(&audio->start_lock, irq);
		return;
	}
	spinlock_unlock(&audio->lock);

	error = audio->ops->start(audio, audio->chunk, audio->chunk_len, &audio->chunk_params);
	if(error != 0) {
		spinlock_lock(&audio->lock);
		if(audio->generation == gen) {
			audio->playing = 0;
			audio->error   = error;
			waiter_wakeup(&audio->wait);
			selwakeup(&audio->sel_write);
		}
		spinlock_unlock(&audio->lock);
	}
	spinlock_unlock_irqrestore(&audio->start_lock, irq);
}

static void audio_kick(struct audio* audio) {
	intr_flags_t irq;
	unsigned int n;
	unsigned int gen;

	irq = spinlock_lock_irqsave(&audio->lock);
	n   = audio_prepare(audio, &gen);
	spinlock_unlock_irqrestore(&audio->lock, irq);

	if(n > 0) audio_start_prepared(audio, gen);
}

void audio_done(struct audio* audio) {
	intr_flags_t irq;
	unsigned int n;
	unsigned int gen;

	irq = spinlock_lock_irqsave(&audio->lock);
	if(!audio->playing) {
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return;
	}
	audio->played += audio->chunk_len;
	audio->playing = 0;
	n	       = audio_prepare(audio, &gen);
	waiter_wakeup(&audio->wait);
	selwakeup(&audio->sel_write);
	spinlock_unlock_irqrestore(&audio->lock, irq);

	if(n > 0) audio_start_prepared(audio, gen);
}

static void audio_stop(struct audio* audio) {
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&audio->lock);
	audio->generation++;
	audio->count   = 0;
	audio->head    = audio->tail;
	audio->playing = 0;
	audio->error   = 0;
	waiter_wakeup(&audio->wait);
	selwakeup(&audio->sel_write);
	spinlock_unlock_irqrestore(&audio->lock, irq);

	irq = spinlock_lock_irqsave(&audio->start_lock);
	if(audio->ops->halt != NULL) audio->ops->halt(audio);
	spinlock_unlock_irqrestore(&audio->start_lock, irq);
}

static int audio_drain(struct audio* audio) {
	intr_flags_t irq;
	int	     error;

	error = 0;
	irq   = spinlock_lock_irqsave(&audio->lock);
	while(audio->playing || audio->count > 0) {
		unsigned int n;
		unsigned int gen;

		if(audio->error != 0) {
			error	       = audio->error;
			audio->count   = 0;
			audio->head    = audio->tail;
			audio->playing = 0;
			break;
		}
		n = audio_prepare(audio, &gen);
		if(n > 0) {
			spinlock_unlock_irqrestore(&audio->lock, irq);
			audio_start_prepared(audio, gen);
			irq = spinlock_lock_irqsave(&audio->lock);
			continue;
		}
		waiter_sleep(&audio->wait, &audio->lock, irq);
		if(signal_pending_eintr(proc_current())) {
			audio->count   = 0;
			audio->head    = audio->tail;
			audio->playing = 0;
			error	       = EINTR;
			break;
		}
	}
	spinlock_unlock_irqrestore(&audio->lock, irq);

	return error;
}

static int audiodev_open(dev_t dev, int flags, int mode) {
	struct audio* audio;
	intr_flags_t  irq;
	int	      error;

	audio = audiodev_lookup(dev);
	if(audio == NULL) return ENXIO;
	if((flags & O_ACCMODE) == O_RDONLY) return 0;

	irq = spinlock_lock_irqsave(&audio->lock);
	if(audio->writer) {
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return EBUSY;
	}
	audio->writer	       = 1;
	audio->error	       = 0;
	audio->played	       = 0;
	audio->params.rate     = 8000;
	audio->params.format   = AUDIO_FORMAT_U8;
	audio->params.channels = 1;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	error = audio->ops->open != NULL ? audio->ops->open(audio) : 0;
	if(error != 0) {
		irq	      = spinlock_lock_irqsave(&audio->lock);
		audio->writer = 0;
		spinlock_unlock_irqrestore(&audio->lock, irq);
	}

	return error;
}

static int audiodev_close(dev_t dev, int flags, int mode) {
	struct audio* audio;
	intr_flags_t  irq;
	int	      halt;

	audio = audiodev_lookup(dev);
	if(audio == NULL) return ENXIO;
	if((flags & O_ACCMODE) == O_RDONLY) return 0;

	mutex_lock(&audio->wlock);

	halt = audio_drain(audio) == EINTR;
	if(halt) audio_stop(audio);
	if(audio->ops->close != NULL) audio->ops->close(audio);

	irq	      = spinlock_lock_irqsave(&audio->lock);
	audio->writer = 0;
	waiter_wakeup(&audio->wait);
	selwakeup(&audio->sel_write);
	spinlock_unlock_irqrestore(&audio->lock, irq);

	mutex_unlock(&audio->wlock);
	return 0;
}

static int audiodev_read(dev_t dev, struct uio* uio, int flags) {
	return EINVAL;
}

static int audiodev_write(dev_t dev, struct uio* uio, int flags) {
	struct audio* audio;
	unsigned char buf[512];
	size_t	      total;
	int	      error;

	audio = audiodev_lookup(dev);
	if(audio == NULL) return ENXIO;

	total = uio->uio_resid;
	error = 0;

	mutex_lock(&audio->wlock);
	while(uio->uio_resid > 0) {
		intr_flags_t irq;
		unsigned int space;
		unsigned int n;
		unsigned int copied;
		size_t	     before;
		unsigned int first;

		irq = spinlock_lock_irqsave(&audio->lock);
		if(audio->dev == DEVICE_ERROR) {
			spinlock_unlock_irqrestore(&audio->lock, irq);
			error = ENXIO;
			goto out;
		}
		while(AUDIO_RING_SIZE - audio->count == 0) {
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
		}
		if(audio->error != 0) {
			error = audio->error;
			spinlock_unlock_irqrestore(&audio->lock, irq);
			goto out;
		}
		space = AUDIO_RING_SIZE - audio->count;
		spinlock_unlock_irqrestore(&audio->lock, irq);

		n = sizeof(buf);
		if(n > space) n = space;
		if(n > uio->uio_resid) n = (unsigned int)uio->uio_resid;

		before = uio->uio_resid;
		error  = uiomove(buf, n, uio);
		copied = (unsigned int)(before - uio->uio_resid);
		if(copied > 0) {
			irq   = spinlock_lock_irqsave(&audio->lock);
			first = AUDIO_RING_SIZE - audio->tail;
			if(first > copied) first = copied;
			memcpy(audio->ring + audio->tail, buf, first);
			if(copied > first) memcpy(audio->ring, buf + first, copied - first);
			audio->tail = (audio->tail + copied) % AUDIO_RING_SIZE;
			audio->count += copied;
			spinlock_unlock_irqrestore(&audio->lock, irq);
			audio_kick(audio);
		}
		if(error != 0) break;
	}

out:
	mutex_unlock(&audio->wlock);
	if(uio->uio_resid < total) return 0;
	return error;
}

static int audio_format_to_afmt(unsigned int format) {
	if(format == AUDIO_FORMAT_U8) return AFMT_U8;
	return 0;
}

static unsigned int audio_afmt_to_format(int afmt) {
	if(afmt == AFMT_U8) return AUDIO_FORMAT_U8;
	return 0;
}

static int audio_set_params(struct audio* audio, struct audio_params* params) {
	intr_flags_t irq;
	int	     error;

	if(audio->ops->set_params == NULL) {
		irq	= spinlock_lock_irqsave(&audio->lock);
		*params = audio->params;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		return 0;
	}

	error = audio->ops->set_params(audio, params);
	if(error != 0) return error;

	irq	      = spinlock_lock_irqsave(&audio->lock);
	audio->params = *params;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	return 0;
}

static int audiodev_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct audio*	    audio;
	struct audio_params params;
	audio_buf_info*	    info;
	count_info*	    count;
	intr_flags_t	    irq;
	unsigned int	    free_bytes;
	int		    value;
	int		    error;
	int		    readonly;

	audio = audiodev_lookup(dev);
	if(audio == NULL) return ENXIO;
	readonly = (flags & O_ACCMODE) == O_RDONLY;

	switch(cmd) {
	case SNDCTL_DSP_GETFMTS:
		*(int*)data = audio->ops->formats & AUDIO_FORMAT_U8 ? AFMT_U8 : 0;
		return 0;
	case SNDCTL_DSP_GETCAPS:
		value = 0;
		if(audio->ops->caps & AUDIO_CAP_DUPLEX) value |= DSP_CAP_DUPLEX;
		if(audio->ops->caps & AUDIO_CAP_TRIGGER) value |= DSP_CAP_TRIGGER;
		if(audio->ops->caps & AUDIO_CAP_MMAP) value |= DSP_CAP_MMAP;
		if(audio->ops->caps & AUDIO_CAP_MULTI) value |= DSP_CAP_MULTI;
		*(int*)data = value;
		return 0;
	case SNDCTL_DSP_GETBLKSIZE:
		*(int*)data = AUDIO_CHUNK_SIZE;
		return 0;
	case SNDCTL_DSP_GETOSPACE:
		info	   = data;
		irq	   = spinlock_lock_irqsave(&audio->lock);
		free_bytes = AUDIO_RING_SIZE - audio->count;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		info->fragments	 = (int)(free_bytes / AUDIO_CHUNK_SIZE);
		info->fragstotal = AUDIO_RING_SIZE / AUDIO_CHUNK_SIZE;
		info->fragsize	 = AUDIO_CHUNK_SIZE;
		info->bytes	 = (int)free_bytes;
		return 0;
	case SNDCTL_DSP_GETODELAY:
		irq   = spinlock_lock_irqsave(&audio->lock);
		value = (int)(audio->count + (audio->playing ? audio->chunk_len : 0));
		spinlock_unlock_irqrestore(&audio->lock, irq);
		*(int*)data = value;
		return 0;
	case SNDCTL_DSP_GETOPTR:
		count	      = data;
		irq	      = spinlock_lock_irqsave(&audio->lock);
		count->bytes  = (int)audio->played;
		count->blocks = (int)(audio->played / AUDIO_CHUNK_SIZE);
		count->ptr    = (int)audio->head;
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
		mutex_lock(&audio->wlock);
		audio_stop(audio);
		irq	      = spinlock_lock_irqsave(&audio->lock);
		audio->played = 0;
		spinlock_unlock_irqrestore(&audio->lock, irq);
		mutex_unlock(&audio->wlock);
		return 0;
	case SNDCTL_DSP_SYNC:
		mutex_lock(&audio->wlock);
		error = audio_drain(audio);
		if(error == EINTR) audio_stop(audio);
		mutex_unlock(&audio->wlock);
		return error;
	case SNDCTL_DSP_SPEED:
	case SNDCTL_DSP_STEREO:
	case SNDCTL_DSP_CHANNELS:
	case SNDCTL_DSP_SETFMT:
		break;
	default:
		return ENOTTY;
	}

	mutex_lock(&audio->wlock);
	irq    = spinlock_lock_irqsave(&audio->lock);
	params = audio->params;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	value = *(int*)data;
	if(cmd == SNDCTL_DSP_SPEED) {
		if(value < 0) {
			mutex_unlock(&audio->wlock);
			return EINVAL;
		}
		if(value != 0) params.rate = (unsigned int)value;
	} else if(cmd == SNDCTL_DSP_STEREO) {
		params.channels = value != 0 ? 2 : 1;
	} else if(cmd == SNDCTL_DSP_CHANNELS) {
		if(value < 0) {
			mutex_unlock(&audio->wlock);
			return EINVAL;
		}
		if(value != 0) params.channels = (unsigned int)value;
	} else {
		if(value != AFMT_QUERY) params.format = audio_afmt_to_format(value);
	}

	error = audio_set_params(audio, &params);
	mutex_unlock(&audio->wlock);
	if(error != 0) return error;

	if(cmd == SNDCTL_DSP_SPEED) *(int*)data = (int)params.rate;
	else if(cmd == SNDCTL_DSP_STEREO)
		*(int*)data = params.channels > 1 ? 1 : 0;
	else if(cmd == SNDCTL_DSP_CHANNELS)
		*(int*)data = (int)params.channels;
	else
		*(int*)data = audio_format_to_afmt(params.format);

	return 0;
}

static int audiodev_poll(dev_t dev, int events) {
	struct audio* audio;
	intr_flags_t  irq;
	int	      ready;

	audio = audiodev_lookup(dev);
	if(audio == NULL) return 0;

	ready = 0;
	irq   = spinlock_lock_irqsave(&audio->lock);
	if((events & SEL_WRITE) && (AUDIO_RING_SIZE - audio->count > 0 || audio->error != 0)) ready |= SEL_WRITE;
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

	audio->device	       = device;
	audio->ops	       = ops;
	audio->params.rate     = 8000;
	audio->params.format   = AUDIO_FORMAT_U8;
	audio->params.channels = 1;
	audio->writer	       = 0;
	audio->playing	       = 0;
	audio->error	       = 0;
	audio->head	       = 0;
	audio->tail	       = 0;
	audio->count	       = 0;
	audio->chunk_len       = 0;
	audio->generation      = 0;
	audio->chunk_gen       = 0;
	audio->played	       = 0;
	audio->sel_write.proc  = NULL;
	spinlock_init(&audio->lock);
	spinlock_init(&audio->start_lock);
	waiter_init(&audio->wait);
	mutex_init(&audio->wlock);

	name	   = cdev_find_device("dsp", &existing) != 0 ? "dsp" : "dsp%u";
	audio->dev = cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_AUDIO, DEVICE_MINOR_ANY), device, name);

	return audio->dev;
}

void audiodev_detach(struct audio* audio) {
	intr_flags_t irq;

	audio_stop(audio);

	irq	      = spinlock_lock_irqsave(&audio->lock);
	audio->writer = 0;
	spinlock_unlock_irqrestore(&audio->lock, irq);

	cdev_unregister_device(audio->dev);
	audio->dev = DEVICE_ERROR;
}
