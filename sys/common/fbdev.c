#include <sys/fbdev.h>
#include <sys/fb.h>
#include <sys/major.h>
#include <sys/errno.h>
#include <sys/spinlock.h>
#include <sys/ioctl.h>
#include <sys/fcntl.h>
#include <sys/uaccess.h>

#include "../dev/fb.h"

#include <stdio.h>
#include <string.h>

#define FB_MAX 4

struct fb_entry {
	struct device*	     fb;
	struct fb_transport* transport;
	int		     writer;
	void (*cons_suspend)(void* arg, int suspend);
	void*	   cons_arg;
	spinlock_t lock;
};

static unsigned char   fb_wbuf[8192]; /* writer is exclusive */
static struct fb_entry fb_entries[FB_MAX];
static int	       fb_count;

void fb_register(struct device* fb, struct fb_transport* transport) {
	char name[8];

	if(fb_count >= FB_MAX) return;

	fb_entries[fb_count].fb	       = fb;
	fb_entries[fb_count].transport = transport;
	spinlock_init(&fb_entries[fb_count].lock);
	snprintf(name, sizeof(name), "fb%d", fb_count);
	cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_FB, (unsigned int)fb_count), fb, name);
	fb_count++;
}

void fb_cons_register(struct device* fb, void (*suspend)(void* arg, int suspend), void* arg) {
	int i;

	for(i = 0; i < fb_count; i++) {
		if(fb_entries[i].fb != fb) continue;
		fb_entries[i].cons_suspend = suspend;
		fb_entries[i].cons_arg	   = arg;
		return;
	}
}

static struct fb_entry* fb_lookup(dev_t dev) {
	unsigned int minor = DEVICE_MINOR(dev);

	if(minor >= (unsigned int)fb_count) return NULL;

	return &fb_entries[minor];
}

static unsigned int fb_size(struct fb_transport* transport) {
	return (unsigned int)transport->pitch * (unsigned int)transport->height;
}

static int fb_open(dev_t dev, int flags, int mode) {
	struct fb_entry* entry = fb_lookup(dev);
	intr_flags_t	 irq;

	if(entry == NULL) return ENXIO;
	if((flags & O_ACCMODE) == O_RDONLY) return 0;
	irq = spinlock_lock_irqsave(&entry->lock);
	if(entry->writer) {
		spinlock_unlock_irqrestore(&entry->lock, irq);
		return EBUSY;
	}
	entry->writer = 1;
	spinlock_unlock_irqrestore(&entry->lock, irq);
	if(entry->cons_suspend != NULL) entry->cons_suspend(entry->cons_arg, 1);
	return 0;
}

static int fb_close(dev_t dev, int flags, int mode) {
	struct fb_entry* entry = fb_lookup(dev);
	intr_flags_t	 irq;

	if(entry == NULL) return ENXIO;
	if((flags & O_ACCMODE) == O_RDONLY) return 0;
	irq	      = spinlock_lock_irqsave(&entry->lock);
	entry->writer = 0;
	spinlock_unlock_irqrestore(&entry->lock, irq);
	if(entry->cons_suspend != NULL) entry->cons_suspend(entry->cons_arg, 0);
	return 0;
}

static int fb_read(dev_t dev, struct uio* uio, int flags) {
	struct fb_entry* entry = fb_lookup(dev);
	unsigned char	 buf[512];
	unsigned int	 size;
	int		 error = 0;

	if(entry == NULL) return ENXIO;
	if(entry->transport->read == NULL) return EIO;
	if(uio->uio_offset < 0) return EINVAL;

	size = fb_size(entry->transport);
	while(uio->uio_resid > 0 && uio->uio_offset < (off_t)size) {
		unsigned int n = size - (unsigned int)uio->uio_offset;

		if(n > sizeof(buf)) n = sizeof(buf);
		if(n > uio->uio_resid) n = (unsigned int)uio->uio_resid;
		if(entry->transport->read(entry->fb, (unsigned int)uio->uio_offset, buf, n) != 0) return EIO;

		error = uiomove(buf, n, uio);
		if(error != 0) break;
	}

	return error;
}

static int fb_write(dev_t dev, struct uio* uio, int flags) {
	struct fb_entry* entry = fb_lookup(dev);
	unsigned char*	 buf   = fb_wbuf;
	unsigned int	 size;
	int		 error = 0;

	if(entry == NULL) return ENXIO;
	if(uio->uio_offset < 0) return EINVAL;

	size = fb_size(entry->transport);
	while(uio->uio_resid > 0 && uio->uio_offset < (off_t)size) {
		unsigned int off = (unsigned int)uio->uio_offset;
		unsigned int n	 = size - off;

		if(n > sizeof(fb_wbuf)) n = sizeof(fb_wbuf);
		if(n > uio->uio_resid) n = (unsigned int)uio->uio_resid;

		error = uiomove(buf, n, uio);
		if(error != 0) break;
		if(entry->transport->write(entry->fb, off, buf, n) != 0) return EIO;
	}

	return error;
}

static int fb_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct fb_entry*     entry = fb_lookup(dev);
	struct fb_transport* transport;

	if(entry == NULL) return ENXIO;

	transport = entry->transport;
	if(cmd == DIOCGSIZE) {
		*(off_t*)data = (off_t)fb_size(transport);
		return 0;
	} else if(cmd == FBIOGETINFO) {
		struct fb_info* info = data;

		memset(info, 0, sizeof(*info));
		info->width	      = transport->width;
		info->height	      = transport->height;
		info->pitch	      = transport->pitch;
		info->bpp	      = transport->bpp;
		info->size	      = (int)fb_size(transport);
		info->red_mask_size   = transport->red_mask_size;
		info->red_mask_pos    = transport->red_mask_pos;
		info->green_mask_size = transport->green_mask_size;
		info->green_mask_pos  = transport->green_mask_pos;
		info->blue_mask_size  = transport->blue_mask_size;
		info->blue_mask_pos   = transport->blue_mask_pos;
		return 0;
	} else if(cmd == FBIOBLIT) {
		struct fb_blit* blit = data;
		unsigned int	size = fb_size(transport);
		unsigned char*	src  = (unsigned char*)blit->pixels;
		int		y;

		if(!entry->writer) return EPERM;
		if(blit->width <= 0 || blit->height <= 0 ||
		   blit->dstpitch != transport->pitch ||
		   blit->srcpitch < blit->width ||
		   blit->srcpitch > 1048576 ||
		   blit->off < 0 ||
		   (unsigned int)blit->off >= size ||
		   blit->width > transport->pitch ||
		   blit->off % transport->pitch + blit->width >
		       transport->pitch ||
		   blit->off / transport->pitch + blit->height >
		       transport->height)
			return EINVAL;
		if(blit->width == blit->dstpitch &&
		   blit->width == blit->srcpitch) {
			unsigned int total = (unsigned int)blit->width *
					     (unsigned int)blit->height;
			unsigned int done = 0;
			while(done < total) {
				unsigned int n = total - done;
				if(n > sizeof(fb_wbuf)) n = sizeof(fb_wbuf);
				if(copyin(fb_wbuf, src + done, n) != 0)
					return EFAULT;
				if(transport->write(entry->fb,
						    (unsigned int)blit->off + done,
						    fb_wbuf, n) != 0)
					return EIO;
				done += n;
			}
			return 0;
		}
		for(y = 0; y < blit->height; y++) {
			int done = 0;
			while(done < blit->width) {
				int n = blit->width - done;
				if(n > (int)sizeof(fb_wbuf))
					n = sizeof(fb_wbuf);
				if(copyin(fb_wbuf,
					  src + y * blit->srcpitch + done,
					  n) != 0)
					return EFAULT;
				if(transport->write(entry->fb,
						    (unsigned int)blit->off +
							(unsigned int)y * (unsigned int)blit->dstpitch +
							(unsigned int)done,
						    fb_wbuf, n) != 0)
					return EIO;
				done += n;
			}
		}
		return 0;
	} else if(cmd == FBIOSETPALETTE) {
		struct fb_palette* palette = data;

		if(transport->set_palette == NULL) return EIO;
		if(palette->index < 0 || palette->index > 255) return EINVAL;

		return transport->set_palette(entry->fb, palette->index, palette->r, palette->g, palette->b) == 0 ? 0 : EIO;
	} else {
		return EINVAL;
	}
}

static int fb_mmap(dev_t dev, unsigned int* phys, unsigned int* size) {
	struct fb_entry* entry = fb_lookup(dev);
	if(entry == NULL || entry->transport->phys_base == 0 || !entry->writer) return ENODEV;
	*phys = entry->transport->phys_base;
	*size = fb_size(entry->transport);
	return 0;
}

struct cdevsw fb_cdevsw = {
    fb_open,
    fb_close,
    fb_read,
    fb_write,
    fb_ioctl,
    NULL,
    NULL,
    fb_mmap};
