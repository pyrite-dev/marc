#ifndef __FB_H__
#define __FB_H__

#include <sys/device.h>

struct fb_transport {
	int width;
	int height;
	int pitch;
	int bpp;

	unsigned char red_mask_size;
	unsigned char red_mask_pos;
	unsigned char green_mask_size;
	unsigned char green_mask_pos;
	unsigned char blue_mask_size;
	unsigned char blue_mask_pos;

	const unsigned char (*palette)[3];
	unsigned int		palette_size;

	int (*write)(struct device* fb, unsigned int offset, const unsigned char* data, unsigned int len);
	int (*set_palette)(struct device* fb, int index, int r, int g, int b);
};

#endif
