#ifndef __SYS_FB_H__
#define __SYS_FB_H__

#include <sys/cdefs.h>
#include <sys/ioctl.h>

/* pixel data is native-endian, sub-byte pixels MSB first (see fb.h) */
struct fb_info {
	int width;
	int height;
	int pitch; /* bytes per scanline */
	int bpp;
	int size; /* pitch * height */

	/* all zero for palette modes (bpp <= 8) */
	unsigned char red_mask_size;
	unsigned char red_mask_pos;
	unsigned char green_mask_size;
	unsigned char green_mask_pos;
	unsigned char blue_mask_size;
	unsigned char blue_mask_pos;
};

struct fb_palette {
	int index;
	int r;
	int g;
	int b;
};

/* byte rectangle copy into the fb; pixels is a user pointer,
 * width/height/pitches are in bytes. For shadow flushers on
 * banked fb, where one write() per row is syscall-bound. */
struct fb_blit {
	int   off; /* byte offset in fb */
	int   width;
	int   height;
	int   dstpitch;
	int   srcpitch;
	void* pixels;
};

#define FBIOGETINFO    _IOR('F', 1, struct fb_info)
#define FBIOSETPALETTE _IOW('F', 2, struct fb_palette)
#define FBIOBLIT       _IOW('F', 3, struct fb_blit)

#endif
