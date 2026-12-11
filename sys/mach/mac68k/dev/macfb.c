#include <sys/device.h>
#include <sys/spinlock.h>
#include <sys/tty.h>
#include <sys/ttydev.h>
#include <sys/font.h>

#include <machine/bootinfo.h>
#include <machine/mac_hw.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct macfb_softc {
	struct tty tty;

	spinlock_t lock;

	volatile unsigned char* screen;

	unsigned int width;
	unsigned int height;
	unsigned int row_bytes;
	unsigned int cols;
	unsigned int rows;
	unsigned int bpp;

	int x;
	int y;
	int cursor_on;
};

static void macfb_set_pixel(struct macfb_softc* softc, unsigned int x, unsigned int y, int ink) {
	volatile unsigned char* row = softc->screen + y * softc->row_bytes;

	switch(softc->bpp) {
	case 1:
	{
		unsigned char mask = 0x80 >> (x & 7);

		if(ink)
			row[x >> 3] &= ~mask;
		else
			row[x >> 3] |= mask;
		break;
	}
	case 2:
	{
		unsigned int  shift = 6 - (x & 3) * 2;
		unsigned char value = ink ? 0x0 : 0x3;

		row[x >> 2] = (row[x >> 2] & ~(0x3 << shift)) | (value << shift);
		break;
	}
	case 4:
	{
		unsigned int  shift = (x & 1) * 4;
		unsigned char value = ink ? 0x0 : 0xf;

		row[x >> 1] = (row[x >> 1] & ~(0xf << shift)) | (value << shift);
		break;
	}
	case 8:
		row[x] = ink ? 0x00 : 0xff;
		break;
	case 16:
		((volatile unsigned short*)row)[x] = ink ? 0x0000 : 0xffff;
		break;
	case 32:
		((volatile unsigned int*)row)[x] = ink ? 0x00000000 : 0xffffffff;
		break;
	}
}

static void macfb_invert_pixel(struct macfb_softc* softc, unsigned int x, unsigned int y) {
	volatile unsigned char* row = softc->screen + y * softc->row_bytes;

	switch(softc->bpp) {
	case 1:
		row[x >> 3] ^= 0x80 >> (x & 7);
		break;
	case 2:
		row[x >> 2] ^= 0x3 << (6 - (x & 3) * 2);
		break;
	case 4:
		row[x >> 1] ^= 0xf << ((x & 1) * 4);
		break;
	case 8:
		row[x] ^= 0xff;
		break;
	case 16:
		((volatile unsigned short*)row)[x] ^= 0xffff;
		break;
	case 32:
		((volatile unsigned int*)row)[x] ^= 0xffffffff;
		break;
	}
}

static void macfb_glyph_row(struct macfb_softc* softc, int cx, int cy, const unsigned char* glyph, int row) {
	unsigned char ink = glyph[row];
	int	      i;

	for(i = 0; i < 8; i++) {
		macfb_set_pixel(softc, cx * 8 + i, cy * 8 + row, (ink & (1 << i)) != 0);
	}
}

static unsigned char macfb_reverse(unsigned char value) {
	value = (unsigned char)((value >> 4) | (value << 4));
	value = (unsigned char)(((value & 0xcc) >> 2) | ((value & 0x33) << 2));
	value = (unsigned char)(((value & 0xaa) >> 1) | ((value & 0x55) << 1));

	return value;
}

static void macfb_draw_glyph(struct macfb_softc* softc, int c) {
	const unsigned char* glyph = font[c & 0x7f];
	int		     row;

	if(softc->bpp == 1) {
		volatile unsigned char* rowp = softc->screen + (unsigned int)softc->y * 8 * softc->row_bytes + softc->x;

		for(row = 0; row < 8; row++) rowp[row * softc->row_bytes] = (unsigned char)~macfb_reverse(glyph[row]);
		return;
	}

	if(softc->bpp == 8) {
		volatile unsigned char* rowp = softc->screen + (unsigned int)softc->y * 8 * softc->row_bytes + (unsigned int)softc->x * 8;

		for(row = 0; row < 8; row++) {
			unsigned char ink = glyph[row];
			int	      i;

			for(i = 0; i < 8; i++) rowp[row * softc->row_bytes + i] = (ink & (1 << i)) ? 0x00 : 0xff;
		}
		return;
	}

	for(row = 0; row < 8; row++) macfb_glyph_row(softc, softc->x, softc->y, glyph, row);
}

static void macfb_clear_glyph(struct macfb_softc* softc, int cx, int cy) {
	int row;
	int i;

	if(softc->bpp == 1) {
		volatile unsigned char* rowp = softc->screen + (unsigned int)cy * 8 * softc->row_bytes + cx;

		for(row = 0; row < 8; row++) rowp[row * softc->row_bytes] = 0xff;
		return;
	}

	if(softc->bpp == 8) {
		volatile unsigned char* rowp = softc->screen + (unsigned int)cy * 8 * softc->row_bytes + (unsigned int)cx * 8;

		for(row = 0; row < 8; row++) {
			for(i = 0; i < 8; i++) rowp[row * softc->row_bytes + i] = 0xff;
		}
		return;
	}

	for(row = 0; row < 8; row++) {
		for(i = 0; i < 8; i++) macfb_set_pixel(softc, cx * 8 + i, cy * 8 + row, 0);
	}
}

static void macfb_newline(struct macfb_softc* softc) {
	softc->x = 0;
	softc->y++;

	if(softc->y >= (int)softc->rows) {
		memmove((void*)softc->screen,
			(void*)(softc->screen + 8 * softc->row_bytes),
			(softc->height - 8) * softc->row_bytes);
		memset((void*)(softc->screen + (softc->height - 8) * softc->row_bytes), 0xff, 8 * softc->row_bytes);
		softc->y = (int)softc->rows - 1;
	}
}

static void macfb_cursor_toggle(struct macfb_softc* softc) {
	int i;
	int j;

	if(softc->x < 0 || softc->y < 0) return;
	if(softc->x >= (int)softc->cols || softc->y >= (int)softc->rows) return;

	if(softc->bpp == 1) {
		volatile unsigned char* rowp = softc->screen + (unsigned int)softc->y * 8 * softc->row_bytes + softc->x;

		for(j = 0; j < 8; j++) rowp[j * softc->row_bytes] ^= 0xff;
		return;
	}

	if(softc->bpp == 8) {
		volatile unsigned char* rowp = softc->screen + (unsigned int)softc->y * 8 * softc->row_bytes + (unsigned int)softc->x * 8;

		for(j = 0; j < 8; j++) {
			for(i = 0; i < 8; i++) rowp[j * softc->row_bytes + i] ^= 0xff;
		}
		return;
	}

	for(j = 0; j < 8; j++) {
		for(i = 0; i < 8; i++) {
			macfb_invert_pixel(softc, softc->x * 8 + i, softc->y * 8 + j);
		}
	}
}

static void macfb_cursor_hide(struct macfb_softc* softc) {
	if(!softc->cursor_on) return;

	macfb_cursor_toggle(softc);
	softc->cursor_on = 0;
}

static void macfb_cursor_show(struct macfb_softc* softc) {
	macfb_cursor_toggle(softc);
	softc->cursor_on = 1;
}

static void macfb_putc(struct tty* tty, int c) {
	struct macfb_softc* softc = tty->device->softc;
	intr_flags_t	    flags = spinlock_lock_irqsave(&softc->lock);

	macfb_cursor_hide(softc);

	if(c == '\r') {
		softc->x = 0;
	} else if(c == '\n') {
		macfb_newline(softc);
	} else if(c == '\t') {
		softc->x = (softc->x + 8) & ~(8 - 1);
	} else if(c == '\b') {
		if(softc->x > 0) {
			softc->x--;
			macfb_clear_glyph(softc, softc->x, softc->y);
		}
	} else if(c >= ' ' && c <= 126) {
		macfb_draw_glyph(softc, c);

		softc->x++;
		if(softc->x >= (int)softc->cols) macfb_newline(softc);
	}

	macfb_cursor_show(softc);

	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void macfb_start(struct tty* tty) {
	unsigned char c;

	while(tty_output_getc(tty, &c)) macfb_putc(tty, c);
}

static const struct tty_ops macfb_tty_ops = {
    macfb_start,
    NULL,
    NULL,
    macfb_putc};

static int macfb_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int macfb_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct macfb_softc* softc;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	spinlock_init(&softc->lock);

	softc->width  = boot_screen_width;
	softc->height = boot_screen_height;

	if(softc->width == 0 || softc->height == 0) {
		softc->width  = 512;
		softc->height = 342;
	}

	softc->row_bytes = MAC_SCREENROW;

	if(softc->row_bytes == 0xffff || softc->row_bytes == 0) {
		softc->row_bytes = softc->width / 8;
	}

	softc->bpp = (softc->row_bytes * 8) / softc->width;

	softc->cols   = softc->width / 8;
	softc->rows   = softc->height / 8;
	softc->screen = (volatile unsigned char*)MAC_SCRNBASE;

	memset((void*)softc->screen, 0xff, softc->row_bytes * softc->height);

	if(ttydev_init(self, &softc->tty, NULL, &macfb_tty_ops, 9600) == DEVICE_ERROR) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	snprintf(self->desc, sizeof(self->desc), "%dx%dx%d", softc->width, softc->height, softc->bpp);

	return 0;
}

static void macfb_detach(struct device* self) {
	struct macfb_softc* softc = self->softc;

	if(softc == NULL) return;

	ttydev_detach(self);

	free(softc);
	self->softc = NULL;
}

struct device_driver macfb_driver = {
    "macfb",
    macfb_match,
    macfb_attach,
    NULL,
    macfb_detach,
    NULL};
