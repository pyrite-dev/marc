#include <sys/device.h>

#include <machine/bootinfo.h>
#include <machine/mac_hw.h>

#include "../../../dev/fb.h"
#include <sys/fbdev.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct macfb_softc {
	struct fb_transport transport;

	unsigned char palette[256][3];

	volatile unsigned char* screen;
	unsigned int		fb_size;
};

static int macfb_write(struct device* fb, unsigned int offset, const unsigned char* data, unsigned int len) {
	struct macfb_softc* softc = fb->softc;
	unsigned int	    i;

	if(offset > softc->fb_size || len > softc->fb_size - offset) return -1;

	if(softc->transport.bpp == 16 || softc->transport.bpp == 32) {
		unsigned int bytes = (unsigned int)softc->transport.bpp / 8;

		for(i = 0; i + bytes <= len; i += bytes) {
			unsigned int j;

			for(j = 0; j < bytes; j++) softc->screen[offset + i + j] = data[i + bytes - 1 - j];
		}
		if(i < len) memcpy((void*)(softc->screen + offset + i), data + i, len - i);
	} else {
		memcpy((void*)(softc->screen + offset), data, len);
	}

	return 0;
}

static int macfb_read(struct device* fb, unsigned int offset, unsigned char* data, unsigned int len) {
	struct macfb_softc* softc = fb->softc;
	unsigned int	    i;

	if(offset > softc->fb_size || len > softc->fb_size - offset) return -1;

	if(softc->transport.bpp == 16 || softc->transport.bpp == 32) {
		unsigned int bytes = (unsigned int)softc->transport.bpp / 8;

		for(i = 0; i + bytes <= len; i += bytes) {
			unsigned int j;

			for(j = 0; j < bytes; j++) data[i + j] = softc->screen[offset + i + bytes - 1 - j];
		}
		if(i < len) memcpy(data + i, (void*)(softc->screen + offset + i), len - i);
	} else {
		memcpy(data, (void*)(softc->screen + offset), len);
	}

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

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	width  = boot_screen_width;
	height = boot_screen_height;

	if(width == 0 || height == 0) {
		width  = 512;
		height = 342;
	}

	row_bytes = MAC_SCREENROW;

	if(row_bytes == 0xffff || row_bytes == 0) row_bytes = width / 8;

	bpp = (row_bytes * 8) / width;

	softc->screen  = (volatile unsigned char*)MAC_SCRNBASE;
	softc->fb_size = row_bytes * height;

	softc->transport.width	     = (int)width;
	softc->transport.height	     = (int)height;
	softc->transport.pitch	     = (int)row_bytes;
	softc->transport.bpp	     = (int)bpp;
	softc->transport.cell_h	     = 8; /* native font height, as before fbcons */
	softc->transport.write	     = macfb_write;
	softc->transport.read	     = macfb_read;
	softc->transport.copy	     = macfb_copy;
	softc->transport.set_palette = NULL;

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
