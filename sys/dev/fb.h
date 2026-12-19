#ifndef __FB_H__
#define __FB_H__

#include <sys/device.h>

/*
 * pixel byte order in write() data is little-endian: for bpp >= 8 a
 * pixel's least significant byte comes first whatever the host or
 * the hardware order is
 * a big-endian provider byte-swaps inside its write() (macfb does)
 *
 * for bpp < 8 pixels are packed into bytes most-significant-bit
 * first: the leftmost pixel occupies the highest bits of the first byte
 *
 * copy() may be NULL
 */
struct fb_transport {
	int width;
	int height;
	int pitch; /* bytes per scanline */
	int bpp;   /* 1, 2, 4, 8, 16, 24 or 32 */

	unsigned char red_mask_size;
	unsigned char red_mask_pos;
	unsigned char green_mask_size;
	unsigned char green_mask_pos;
	unsigned char blue_mask_size;
	unsigned char blue_mask_pos;

	const unsigned char (*palette)[3];
	unsigned int palette_size;

	int cell_h;

	int (*write)(struct device* fb, unsigned int offset, const unsigned char* data, unsigned int len);
	int (*read)(struct device* fb, unsigned int offset, unsigned char* data, unsigned int len); /* may be NULL */
	int (*copy)(struct device* fb, unsigned int dst, unsigned int src, unsigned int len);
	int (*set_palette)(struct device* fb, int index, int r, int g, int b);
};

#endif
