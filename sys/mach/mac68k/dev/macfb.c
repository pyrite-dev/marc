#include <sys/device.h>

#include <machine/bootinfo.h>
#include <machine/mac_hw.h>
#include <machine/mac_machine.h>
#include <machine/pmap.h>

#include "../../../dev/fb.h"
#include <sys/fbdev.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct macfb_softc {
	struct fb_transport transport;

	unsigned char palette[256][3];
	int	      palette_last;

	volatile unsigned char* screen;
	unsigned int		fb_size;
};

static int macfb_set_palette(struct device* fb, int index, int r, int g, int b) {
	struct macfb_softc* softc = fb->softc;
	unsigned int	    entries;

	if(softc->transport.bpp >= 16) return -1;
	entries = 1U << softc->transport.bpp;
	if((unsigned int)index >= entries) return -1;

	if(mac68k_machine.via2_type == MAC68K_VIA2_RBV) {
		volatile unsigned char* cmap = (volatile unsigned char*)0x50f24000;

		cmap[0x8] = 0xff;
		cmap[0]	  = (unsigned char)(index + 256 - entries);
		cmap[0x4] = (unsigned char)r;
		cmap[0x4] = (unsigned char)g;
		cmap[0x4] = (unsigned char)b;
	} else if(mac68k_machine.model == MAC68K_MODEL_LC475 ||
		  mac68k_machine.model == MAC68K_MODEL_QUADRA700 ||
		  mac68k_machine.model == MAC68K_MODEL_QUADRA800 ||
		  mac68k_machine.model == MAC68K_MODEL_QUADRA900 ||
		  mac68k_machine.model == MAC68K_MODEL_QUADRA950) {
		volatile unsigned int*	reset = (volatile unsigned int*)0xf9800200;
		volatile unsigned char* lut   = (volatile unsigned char*)0xf9800213;
		int			i;

		if(index != softc->palette_last + 1) {
			*reset = 0;
			for(i = 0; i < index; i++) {
				*lut = softc->palette[i][0];
				*lut = softc->palette[i][1];
				*lut = softc->palette[i][2];
			}
		}
		*lut		    = (unsigned char)r;
		*lut		    = (unsigned char)g;
		*lut		    = (unsigned char)b;
		softc->palette_last = index;
	} else {
		return -1;
	}

	softc->palette[index][0] = (unsigned char)r;
	softc->palette[index][1] = (unsigned char)g;
	softc->palette[index][2] = (unsigned char)b;
	return 0;
}

static int macfb_write(struct device* fb, unsigned int offset, const unsigned char* data, unsigned int len) {
	struct macfb_softc* softc = fb->softc;

	if(offset > softc->fb_size || len > softc->fb_size - offset) return -1;

	memcpy((void*)(softc->screen + offset), data, len);

	return 0;
}

static int macfb_read(struct device* fb, unsigned int offset, unsigned char* data, unsigned int len) {
	struct macfb_softc* softc = fb->softc;

	if(offset > softc->fb_size || len > softc->fb_size - offset) return -1;

	memcpy(data, (void*)(softc->screen + offset), len);

	return 0;
}

static int macfb_copy(struct device* fb, unsigned int dst, unsigned int src, unsigned int len) {
	struct macfb_softc* softc = fb->softc;

	if(dst > softc->fb_size || src > softc->fb_size || len > softc->fb_size - dst || len > softc->fb_size - src)
		return -1;

	memmove((void*)(softc->screen + dst), (void*)(softc->screen + src), len);

	return 0;
}

static int macfb_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int macfb_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct macfb_softc* softc;
	unsigned int	    width;
	unsigned int	    height;
	unsigned int	    row_bytes;
	unsigned int	    bpp;
	unsigned int	    screen;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));
	softc->palette_last = -2;

	width  = boot_screen_width;
	height = boot_screen_height;

	if(width == 0 || height == 0) {
		width  = 512;
		height = 342;
	}

	row_bytes = MAC_SCREENROW;

	if(row_bytes == 0xffff || row_bytes == 0) row_bytes = width / 8;

	bpp = (row_bytes * 8) / width;
	if(mac68k_machine.video_bpp != 0) bpp = (unsigned int)mac68k_machine.video_bpp;

	screen	       = (unsigned int)mac68k_framebuffer_address();
	softc->screen  = (volatile unsigned char*)screen;
	softc->fb_size = row_bytes * height;

	if(pmap_map_kernel(screen, (size_t)softc->fb_size) != 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	softc->transport.width	     = (int)width;
	softc->transport.height	     = (int)height;
	softc->transport.pitch	     = (int)row_bytes;
	softc->transport.bpp	     = (int)bpp;
	softc->transport.cell_h	     = 8; /* native font height, as before fbcons */
	softc->transport.write	     = macfb_write;
	softc->transport.read	     = macfb_read;
	softc->transport.copy	     = macfb_copy;
	softc->transport.set_palette = macfb_set_palette;

	if(bpp == 16) {
		softc->transport.red_mask_size	 = 5;
		softc->transport.red_mask_pos	 = 10;
		softc->transport.green_mask_size = 5;
		softc->transport.green_mask_pos	 = 5;
		softc->transport.blue_mask_size	 = 5;
		softc->transport.blue_mask_pos	 = 0;
	} else if(bpp == 32) {
		softc->transport.red_mask_size	 = 8;
		softc->transport.red_mask_pos	 = 16;
		softc->transport.green_mask_size = 8;
		softc->transport.green_mask_pos	 = 8;
		softc->transport.blue_mask_size	 = 8;
		softc->transport.blue_mask_pos	 = 0;
	}

	if(bpp < 16) {
		unsigned int entries = 1U << bpp;
		unsigned int i;

		if(entries > 256) entries = 256;

		for(i = 0; i < entries; i++) {
			unsigned int v = entries > 1 ? 255 - (i * 255) / (entries - 1) : 255;

			/* Mac CLUTs run from white at index 0 to black at the end. */
			softc->palette[i][0] = (unsigned char)v;
			softc->palette[i][1] = (unsigned char)v;
			softc->palette[i][2] = (unsigned char)v;
		}

		softc->transport.palette      = softc->palette;
		softc->transport.palette_size = entries;
	}

	fb_register(self, &softc->transport);

	snprintf(self->desc, sizeof(self->desc), "%ux%ux%u", width, height, bpp);

	{
		paddr_t locators[DEVICE_LOCATOR_COUNT];
		int	i;

		for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = DEVICE_LOCATOR_UNSET;

		device_attach_any(self, "fbcons", locators);
	}

	return 0;
}

static void macfb_detach(struct device* self) {
	free(self->softc);
	self->softc = NULL;
}

struct device_driver macfb_driver = {
    "macfb",
    macfb_match,
    macfb_attach,
    NULL,
    macfb_detach,
    NULL};
