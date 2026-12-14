#include <sys/device.h>
#include <sys/spinlock.h>
#include <sys/thread.h>
#include <sys/waiter.h>
#include <sys/sched.h>
#include <sys/tty.h>
#include <sys/ttydev.h>
#include <sys/errno.h>
#include <sys/font.h>

#include "fb.h"
#include "vt100.h"

#include <stdlib.h>
#include <string.h>

#define FBCONS_CELL_W 8
#define FBCONS_CELL_H 16

struct fbcons_softc {
	struct tty tty;

	struct device*	      fb;
	struct fb_transport*  transport;
	spinlock_t	      lock;

	waiter_t   waiter;
	spinlock_t waiter_lock;

	thread_t      thread;
	unsigned char stack[4096];

	int	     bytes_per_pixel;
	unsigned int packed[16];

	struct vt100    vt;
	unsigned short* cells;
	int		cursor_x;
	int		cursor_y;
	int		cursor_shown;
	int		defer_flush;
};

static unsigned int fbcons_pack(struct fb_transport* transport, int r, int g, int b) {
	if(transport->bpp == 1) return (r || g || b) ? 1 : 0;

	return ((unsigned int)(r >> (8 - transport->red_mask_size)) << transport->red_mask_pos) |
	       ((unsigned int)(g >> (8 - transport->green_mask_size)) << transport->green_mask_pos) |
	       ((unsigned int)(b >> (8 - transport->blue_mask_size)) << transport->blue_mask_pos);
}

static const unsigned char fbcons_rgb[16][3] = {
    {0, 0, 0},	     {0, 0, 170},   {0, 170, 0},   {0, 170, 170},
    {170, 0, 0},     {170, 0, 170}, {170, 85, 0},  {170, 170, 170},
    {85, 85, 85},    {85, 85, 255}, {85, 255, 85}, {85, 255, 255},
    {255, 85, 85},   {255, 85, 255}, {255, 255, 85}, {255, 255, 255}};

static int fbcons_render_cell(struct fbcons_softc* softc, int cx, int cy, int cursor) {
	struct fb_transport* transport = softc->transport;
	unsigned char	     line[FBCONS_CELL_W * 4];
	unsigned short	     cell = softc->cells[cy * softc->vt.cols + cx];
	unsigned char	     c	  = (unsigned char)cell;
	int		     fg_i = (cell >> 8) & 0x0f;
	int		     bg_i = (cell >> 12) & 0x07;
	unsigned int	     fg	  = softc->packed[fg_i];
	unsigned int	     bg	  = softc->packed[bg_i];
	int		     row, x;

	if(c >= 128) c = '?';

	if(cursor && fg == bg) fg = softc->packed[fg_i ^ 0x0f];

	for(row = 0; row < FBCONS_CELL_H; row++) {
		unsigned char bits = font[c][row / 2];
		unsigned int  off  = (unsigned int)(cy * FBCONS_CELL_H + row) * (unsigned int)transport->pitch +
				    (unsigned int)cx * FBCONS_CELL_W * (unsigned int)softc->bytes_per_pixel / (transport->bpp == 1 ? 8 : 1);
		int	      i;

		if(cursor && row >= FBCONS_CELL_H - 2) bits = 0xff;

		if(transport->bpp == 1) {
			unsigned char byte = 0;

			for(x = 0; x < FBCONS_CELL_W; x++) {
				if(bits & (1 << x)) byte |= (unsigned char)(0x80 >> x);
			}
			if(bg) byte = (unsigned char)~byte;
			line[0] = byte;
		} else {
			for(x = 0; x < FBCONS_CELL_W; x++) {
				unsigned int pixel = (bits & (1 << x)) ? fg : bg;

				for(i = 0; i < softc->bytes_per_pixel; i++) {
					line[x * softc->bytes_per_pixel + i] = (unsigned char)(pixel >> (8 * i));
				}
			}
		}

		if(transport->write(softc->fb, off, line,
				    (unsigned int)(FBCONS_CELL_W * softc->bytes_per_pixel / (transport->bpp == 1 ? 8 : 1))) != 0)
			return -1;
	}

	return 0;
}

static void fbcons_flush_locked(struct fbcons_softc* softc) {
	int x, y;

	if(softc->cursor_shown &&
	   (softc->cursor_x != softc->vt.x || softc->cursor_y != softc->vt.y || softc->vt.dirty[softc->cursor_y / 32] != 0)) {
		if(fbcons_render_cell(softc, softc->cursor_x, softc->cursor_y, 0) != 0) return;
		softc->cursor_shown = 0;
	}

	for(y = 0; y < softc->vt.rows; y++) {
		if(!(softc->vt.dirty[y / 32] & (1U << (y % 32)))) continue;

		for(x = 0; x < softc->vt.cols; x++) {
			if(fbcons_render_cell(softc, x, y, 0) != 0) return;
		}

		softc->vt.dirty[y / 32] &= ~(1U << (y % 32));
	}

	if(fbcons_render_cell(softc, softc->vt.x, softc->vt.y, 1) == 0) {
		softc->cursor_x	    = softc->vt.x;
		softc->cursor_y	    = softc->vt.y;
		softc->cursor_shown = 1;
	}
}


static void fbcons_putc_buffered(struct tty* tty, int c) {
	struct fbcons_softc* softc = tty->device->softc;
	intr_flags_t	     flags;

	flags = spinlock_lock_irqsave(&softc->lock);
	vt100_putc(&softc->vt, c);
	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void fbcons_putc(struct tty* tty, int c) {
	struct fbcons_softc* softc = tty->device->softc;
	intr_flags_t	     flags;

	flags = spinlock_lock_irqsave(&softc->lock);
	vt100_putc(&softc->vt, c);
	if(!softc->defer_flush) fbcons_flush_locked(softc);
	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void fbcons_start(struct tty* tty) {
	struct fbcons_softc* softc = tty->device->softc;
	intr_flags_t	     flags;

	flags = spinlock_lock_irqsave(&softc->waiter_lock);
	waiter_wakeup_one(&softc->waiter);
	spinlock_unlock_irqrestore(&softc->waiter_lock, flags);
}

static const struct tty_ops fbcons_tty_ops = {
    fbcons_start,
    NULL,
    NULL,
    fbcons_putc};

static void fbcons_thread(void* arg) {
	struct fbcons_softc* softc = arg;
	unsigned char	     data;

	while(1) {
		int	     processed = 0;
		intr_flags_t flags     = spinlock_lock_irqsave(&softc->waiter_lock);

		for(;;) {
			if(!tty_output_getc(&softc->tty, &data)) {
				if(processed) break;

				waiter_sleep(&softc->waiter, &softc->waiter_lock, flags);
				continue;
			}

			spinlock_unlock_irqrestore(&softc->waiter_lock, flags);

			fbcons_putc_buffered(&softc->tty, data);
			processed = 1;

			flags = spinlock_lock_irqsave(&softc->waiter_lock);
		}

		spinlock_unlock_irqrestore(&softc->waiter_lock, flags);

		flags = spinlock_lock_irqsave(&softc->lock);
		fbcons_flush_locked(softc);
		spinlock_unlock_irqrestore(&softc->lock, flags);
	}
}

static int fbcons_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int fbcons_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct fbcons_softc* softc;
	int		     i;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->fb	       = parent;
	softc->transport       = parent->softc;
	softc->bytes_per_pixel = softc->transport->bpp == 1 ? 1 : softc->transport->bpp / 8;

	for(i = 0; i < 16; i++) {
		if(softc->transport->bpp == 8) {
			softc->packed[i] = (unsigned int)i;
			if(softc->transport->set_palette != NULL)
				softc->transport->set_palette(parent, i, fbcons_rgb[i][0], fbcons_rgb[i][1], fbcons_rgb[i][2]);
		} else {
			softc->packed[i] = fbcons_pack(softc->transport, fbcons_rgb[i][0], fbcons_rgb[i][1], fbcons_rgb[i][2]);
		}
	}

	softc->cells = malloc(sizeof(unsigned short) * (size_t)(softc->transport->width / FBCONS_CELL_W) *
			      (size_t)(softc->transport->height / FBCONS_CELL_H));
	if(softc->cells == NULL) {
		free(softc);
		return -1;
	}

	vt100_init(&softc->vt, softc->cells, softc->transport->width / FBCONS_CELL_W,
		   softc->transport->height / FBCONS_CELL_H);

	spinlock_init(&softc->lock);
	waiter_init(&softc->waiter);
	spinlock_init(&softc->waiter_lock);

	{
		static const unsigned char zeros[1024];
		unsigned int		   total = (unsigned int)softc->transport->pitch * (unsigned int)softc->transport->height;
		unsigned int		   off	 = 0;

		while(off < total) {
			unsigned int n = total - off;

			if(n > sizeof(zeros)) n = sizeof(zeros);
			if(softc->transport->write(parent, off, zeros, n) != 0) break;
			off += n;
		}
	}

	softc->defer_flush = 1;

	if(ttydev_init(self, &softc->tty, NULL, &fbcons_tty_ops, 9600) == DEVICE_ERROR) {
		free(softc->cells);
		free(softc);
		return -1;
	}

	softc->defer_flush = 0;

	{
		intr_flags_t flags = spinlock_lock_irqsave(&softc->lock);

		fbcons_flush_locked(softc);
		spinlock_unlock_irqrestore(&softc->lock, flags);
	}

	softc->tty.ws_row = (unsigned short)softc->vt.rows;
	softc->tty.ws_col = (unsigned short)softc->vt.cols;

	vbe_active = 1;

	thread_init(&softc->thread, softc->stack, sizeof(softc->stack), fbcons_thread, softc);

	return 0;
}

static void fbcons_enable_ints(struct device* self) {
	struct fbcons_softc* softc = self->softc;

	sched_add(&softc->thread);
}

static void fbcons_detach(struct device* self) {
	struct fbcons_softc* softc = self->softc;

	free(softc->cells);
	free(softc);
}

struct device_driver fbcons_driver = {
    "fbcons",
    fbcons_match,
    fbcons_attach,
    fbcons_enable_ints,
    fbcons_detach,
    NULL};
