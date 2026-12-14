#include <sys/device.h>
#include <sys/spinlock.h>
#include <sys/thread.h>
#include <sys/waiter.h>
#include <sys/sched.h>
#include <sys/tty.h>
#include <sys/ttydev.h>
#include <sys/errno.h>
#include <sys/font.h>
#include <sys/time.h>

#include "fb.h"
#include "vt100.h"

#include <stdlib.h>
#include <string.h>

#define FBCONS_CELL_W 8
#define FBCONS_CELL_H 16

struct fbcons_softc {
	struct tty tty;

	struct device*	     fb;
	struct fb_transport* transport;
	spinlock_t	     lock;

	waiter_t   waiter;
	spinlock_t waiter_lock;

	thread_t      thread;
	unsigned char stack[4096];

	int	     bytes_per_pixel;
	unsigned int packed[16];

	struct vt100	vt;
	unsigned short* cells;
	unsigned short* prev; /* cells as last flushed, for dirty span */
	unsigned char*	line; /* one scanline of pixels */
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
    {0, 0, 0}, {0, 0, 170}, {0, 170, 0}, {0, 170, 170}, {170, 0, 0}, {170, 0, 170}, {170, 85, 0}, {170, 170, 170}, {85, 85, 85}, {85, 85, 255}, {85, 255, 85}, {85, 255, 255}, {255, 85, 85}, {255, 85, 255}, {255, 255, 85}, {255, 255, 255}};

static int fbcons_render_span(struct fbcons_softc* softc, int cy, int x0, int x1, int cursor_x) {
	struct fb_transport* transport	= softc->transport;
	int		     cell_bytes = FBCONS_CELL_W * softc->bytes_per_pixel / (transport->bpp == 1 ? 8 : 1);
	int		     row, cx, x, i;

	for(row = 0; row < FBCONS_CELL_H; row++) {
		unsigned int off = (unsigned int)(cy * FBCONS_CELL_H + row) * (unsigned int)transport->pitch +
				   (unsigned int)x0 * (unsigned int)cell_bytes;
		unsigned char* out = softc->line;

		for(cx = x0; cx <= x1; cx++) {
			unsigned short cell = softc->cells[cy * softc->vt.cols + cx];
			unsigned char  c    = (unsigned char)cell;
			int	       fg_i = (cell >> 8) & 0x0f;
			int	       bg_i = (cell >> 12) & 0x07;
			unsigned int   fg   = softc->packed[fg_i];
			unsigned int   bg   = softc->packed[bg_i];
			unsigned char  bits;

			if(c >= 128) c = '?';
			if(cx == cursor_x && fg == bg) fg = softc->packed[fg_i ^ 0x0f];

			bits = font[c][row / 2];
			if(cx == cursor_x && row >= FBCONS_CELL_H - 2) bits = 0xff;

			if(transport->bpp == 1) {
				unsigned char byte = 0;

				for(x = 0; x < FBCONS_CELL_W; x++) {
					if(bits & (1 << x)) byte |= (unsigned char)(0x80 >> x);
				}
				if(bg) byte = (unsigned char)~byte;
				*out++ = byte;
			} else {
				for(x = 0; x < FBCONS_CELL_W; x++) {
					unsigned int pixel = (bits & (1 << x)) ? fg : bg;

					for(i = 0; i < softc->bytes_per_pixel; i++) {
						*out++ = (unsigned char)(pixel >> (8 * i));
					}
				}
			}
		}

		if(transport->write(softc->fb, off, softc->line, (unsigned int)(x1 - x0 + 1) * (unsigned int)cell_bytes) != 0)
			return -1;
	}

	return 0;
}

static void fbcons_flush_locked(struct fbcons_softc* softc) {
	int x, y;
	int cursor_dirty = 0;

	if(softc->cursor_shown && (softc->cursor_x != softc->vt.x || softc->cursor_y != softc->vt.y)) {
		if(fbcons_render_span(softc, softc->cursor_y, softc->cursor_x, softc->cursor_x, -1) != 0) return;
		softc->cursor_shown = 0;
	}

	for(y = 0; y < softc->vt.rows; y++) {
		int x0 = -1;
		int x1 = -1;

		if(!(softc->vt.dirty[y / 32] & (1U << (y % 32)))) continue;

		/* dirty span: only cells that changed since last flush */
		for(x = 0; x < softc->vt.cols; x++) {
			if(softc->cells[y * softc->vt.cols + x] == softc->prev[y * softc->vt.cols + x]) continue;
			if(x0 < 0) x0 = x;
			x1 = x;
		}

		if(x0 >= 0) {
			if(y == softc->vt.y && x0 <= softc->vt.x && softc->vt.x <= x1) cursor_dirty = 1;
			if(fbcons_render_span(softc, y, x0, x1, -1) != 0) return;

			memcpy(&softc->prev[y * softc->vt.cols + x0], &softc->cells[y * softc->vt.cols + x0],
			       (size_t)(x1 - x0 + 1) * sizeof(unsigned short));
		}

		softc->vt.dirty[y / 32] &= ~(1U << (y % 32));
	}

	if(!cursor_dirty && softc->cursor_shown && softc->cursor_x == softc->vt.x && softc->cursor_y == softc->vt.y) return;

	if(fbcons_render_span(softc, softc->vt.y, softc->vt.x, softc->vt.x, softc->vt.x) == 0) {
		softc->cursor_x	    = softc->vt.x;
		softc->cursor_y	    = softc->vt.y;
		softc->cursor_shown = 1;
	}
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

static int fbcons_drain(struct fbcons_softc* softc, int block) {
	unsigned char buf[256];
	int	      total = 0;
	int	      n;
	int	      i;
	intr_flags_t  flags;

	for(;;) {
		n     = 0;
		flags = spinlock_lock_irqsave(&softc->waiter_lock);
		while(n < (int)sizeof(buf) && tty_output_getc(&softc->tty, &buf[n])) n++;
		if(n == 0 && total == 0 && block) {
			waiter_sleep(&softc->waiter, &softc->waiter_lock, flags);
			spinlock_unlock_irqrestore(&softc->waiter_lock, flags);
			continue;
		}
		spinlock_unlock_irqrestore(&softc->waiter_lock, flags);

		if(n == 0) break;

		flags = spinlock_lock_irqsave(&softc->lock);
		for(i = 0; i < n; i++) vt100_putc(&softc->vt, buf[i]);
		spinlock_unlock_irqrestore(&softc->lock, flags);

		total += n;
		if(n < (int)sizeof(buf)) break;
	}

	return total;
}

static void fbcons_thread(void* arg) {
	struct fbcons_softc* softc = arg;

	while(1) {
		intr_flags_t flags;
		int	     n = fbcons_drain(softc, 1);

		if(n >= 512) {
			unsigned long deadline = ticks + ticktime(32);

			while((long)(deadline - ticks) > 0) {
				if(fbcons_drain(softc, 0) > 0) continue;
				sched_sleep_until(ticks + ticktime(1));
			}
			fbcons_drain(softc, 0);
		}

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
	softc->prev  = malloc(sizeof(unsigned short) * (size_t)(softc->transport->width / FBCONS_CELL_W) *
			      (size_t)(softc->transport->height / FBCONS_CELL_H));
	softc->line  = malloc((size_t)softc->transport->pitch);
	if(softc->cells == NULL || softc->prev == NULL || softc->line == NULL) {
		free(softc->cells);
		free(softc->prev);
		free(softc->line);
		free(softc);
		return -1;
	}

	memset(softc->prev, 0xff,
	       sizeof(unsigned short) * (size_t)(softc->transport->width / FBCONS_CELL_W) *
		   (size_t)(softc->transport->height / FBCONS_CELL_H));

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
		free(softc->prev);
		free(softc->line);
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
	free(softc->prev);
	free(softc->line);
	free(softc);
}

struct device_driver fbcons_driver = {
    "fbcons",
    fbcons_match,
    fbcons_attach,
    fbcons_enable_ints,
    fbcons_detach,
    NULL};
