#include <sys/device.h>
#include <sys/interrupt.h>
#include <sys/bus.h>
#include <sys/io.h>
#include <sys/spinlock.h>
#include <sys/thread.h>
#include <sys/waiter.h>
#include <sys/sched.h>
#include <sys/tty.h>
#include <sys/ttydev.h>
#include <sys/errno.h>
#include <sys/time.h>

#include <stdlib.h>
#include <string.h>

#define VGA_WIDTH  80
#define VGA_HEIGHT 25

struct vga_softc {
	struct tty tty;

	bus_space_t space;

	spinlock_t lock;

	waiter_t   waiter;
	spinlock_t waiter_lock;

	thread_t      thread;
	unsigned char stack[4096];

	unsigned short buffer[VGA_WIDTH * VGA_HEIGHT];
	unsigned int   dirty;

	int defer_flush;

	int x;
	int y;

	unsigned char fg;
	unsigned char bg;
	int	      bold;
	int	      reverse;
	int	      wrap_pending;

	int scroll_top;
	int scroll_bottom;

	int	      save_x;
	int	      save_y;
	unsigned char save_fg;
	unsigned char save_bg;
	int	      save_bold;
	int	      save_reverse;

	/* TODO: move these to some common state machine */
	int esc_state;
	int csi_param[8];
	int csi_nparam;
	int csi_priv;
};

static void vga_set_cursor(size_t x, size_t y) {
	unsigned short offset = y * VGA_WIDTH + x;

	outb(0x3D4, 0x0F);
	outb(0x3D5, (unsigned char)(offset) & 0xFF);

	outb(0x3D4, 0x0E);
	outb(0x3D5, (unsigned char)(offset >> 8) & 0xFF);
}

static unsigned short vga_get_cursor(void) {
	unsigned short offset = 0;

	outb(0x3D4, 0x0F);
	offset |= inb(0x3D5);

	outb(0x3D4, 0x0E);
	offset |= (unsigned short)(inb(0x3D5)) << 8;

	return offset;
}

static void vga_start(struct tty* tty) {
	struct vga_softc* softc = tty->device->softc;
	intr_flags_t	  flags;

	flags = spinlock_lock_irqsave(&softc->waiter_lock);
	waiter_wakeup_one(&softc->waiter);
	spinlock_unlock_irqrestore(&softc->waiter_lock, flags);
}

/* all helpers below are called with softc->lock held */

static unsigned short vga_entry(struct vga_softc* softc, int c) {
	unsigned char fg = softc->fg;
	unsigned char bg = softc->bg;
	unsigned char tmp;

	if(softc->bold && fg < 8) fg |= 8;
	if(softc->reverse) {
		tmp = fg;
		fg  = bg;
		bg  = tmp & 7;
	}
	return (unsigned short)c | ((unsigned short)((bg << 4) | (fg & 0x0F)) << 8);
}

static void vga_mark_dirty(struct vga_softc* softc, int y) {
	if(y < 0 || y >= VGA_HEIGHT) return;

	softc->dirty |= 1U << y;
}

static void vga_flush_locked(struct vga_softc* softc) {
	unsigned int dirty = softc->dirty;
	int	     x, y;

	for(y = 0; y < VGA_HEIGHT; y++) {
		if(!(dirty & (1U << y))) continue;

		for(x = 0; x < VGA_WIDTH; x++)
			bus_space_write16(&softc->space, y * VGA_WIDTH + x, softc->buffer[y * VGA_WIDTH + x]);
	}

	softc->dirty = 0;

	vga_set_cursor(softc->x, softc->y);
}

static void vga_flush(struct vga_softc* softc) {
	intr_flags_t flags = spinlock_lock_irqsave(&softc->lock);

	vga_flush_locked(softc);

	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void vga_clear_cells(struct vga_softc* softc, int x0, int y0, int x1, int y1) {
	int x, y;

	for(y = y0; y <= y1; y++) {
		for(x = x0; x <= x1; x++) softc->buffer[y * VGA_WIDTH + x] = vga_entry(softc, ' ');

		vga_mark_dirty(softc, y);
	}
}

static void vga_scroll_up(struct vga_softc* softc, int top, int bottom, int n) {
	int rows = bottom - top + 1;

	if(n > rows) n = rows;

	memmove(&softc->buffer[top * VGA_WIDTH], &softc->buffer[(top + n) * VGA_WIDTH],
		(size_t)(rows - n) * VGA_WIDTH * sizeof(unsigned short));

	vga_clear_cells(softc, 0, bottom - n + 1, VGA_WIDTH - 1, bottom);

	for(; top <= bottom; top++) vga_mark_dirty(softc, top);
}

static void vga_scroll_down(struct vga_softc* softc, int top, int bottom, int n) {
	int rows = bottom - top + 1;

	if(n > rows) n = rows;

	memmove(&softc->buffer[(top + n) * VGA_WIDTH], &softc->buffer[top * VGA_WIDTH],
		(size_t)(rows - n) * VGA_WIDTH * sizeof(unsigned short));

	vga_clear_cells(softc, 0, top, VGA_WIDTH - 1, top + n - 1);

	for(; top <= bottom; top++) vga_mark_dirty(softc, top);
}

static void vga_index(struct vga_softc* softc) {
	if(softc->y == softc->scroll_bottom)
		vga_scroll_up(softc, softc->scroll_top, softc->scroll_bottom, 1);
	else if(softc->y < VGA_HEIGHT - 1)
		softc->y++;
}

static void vga_reverse_index(struct vga_softc* softc) {
	if(softc->y == softc->scroll_top)
		vga_scroll_down(softc, softc->scroll_top, softc->scroll_bottom, 1);
	else if(softc->y > 0)
		softc->y--;
}

static int vga_param(struct vga_softc* softc, int i, int def) {
	if(i < softc->csi_nparam && softc->csi_param[i] >= 0) return softc->csi_param[i];
	return def;
}

static int vga_count(struct vga_softc* softc, int i) {
	int n = vga_param(softc, i, 1);

	return n < 1 ? 1 : n;
}

static void vga_sgr(struct vga_softc* softc) {
	static const unsigned char cmap[8] = {0, 4, 2, 6, 1, 5, 3, 7};
	int			   i, n;

	for(i = 0; i < (softc->csi_nparam > 0 ? softc->csi_nparam : 1); i++) {
		n = vga_param(softc, i, 0);
		if(n == 0) {
			softc->fg      = 7;
			softc->bg      = 0;
			softc->bold    = 0;
			softc->reverse = 0;
		} else if(n == 1)
			softc->bold = 1;
		else if(n == 7)
			softc->reverse = 1;
		else if(n == 22)
			softc->bold = 0;
		else if(n == 27)
			softc->reverse = 0;
		else if(n >= 30 && n <= 37)
			softc->fg = cmap[n - 30];
		else if(n == 39)
			softc->fg = 7;
		else if(n >= 40 && n <= 47)
			softc->bg = cmap[n - 40];
		else if(n == 49)
			softc->bg = 0;
		else if(n >= 90 && n <= 97)
			softc->fg = cmap[n - 90] | 8;
		else if(n >= 100 && n <= 107)
			softc->bg = cmap[n - 100];
		/* no underline, blink, etc */
	}
}

static void vga_csi(struct vga_softc* softc, int c) {
	int n = vga_count(softc, 0);

	softc->wrap_pending = 0;
	switch(c) {
	case 'A':
		softc->y -= n;
		if(softc->y < 0) softc->y = 0;
		break;
	case 'B':
	case 'e':
		softc->y += n;
		if(softc->y >= VGA_HEIGHT) softc->y = VGA_HEIGHT - 1;
		break;
	case 'C':
	case 'a':
		softc->x += n;
		if(softc->x >= VGA_WIDTH) softc->x = VGA_WIDTH - 1;
		break;
	case 'D':
		softc->x -= n;
		if(softc->x < 0) softc->x = 0;
		break;
	case 'E':
		softc->x = 0;
		softc->y += n;
		if(softc->y >= VGA_HEIGHT) softc->y = VGA_HEIGHT - 1;
		break;
	case 'F':
		softc->x = 0;
		softc->y -= n;
		if(softc->y < 0) softc->y = 0;
		break;
	case 'G':
	case '`':
		softc->x = vga_param(softc, 0, 1) - 1;
		if(softc->x < 0) softc->x = 0;
		if(softc->x >= VGA_WIDTH) softc->x = VGA_WIDTH - 1;
		break;
	case 'H':
	case 'f':
		softc->y = vga_param(softc, 0, 1) - 1;
		softc->x = vga_param(softc, 1, 1) - 1;
		if(softc->y < 0) softc->y = 0;
		if(softc->y >= VGA_HEIGHT) softc->y = VGA_HEIGHT - 1;
		if(softc->x < 0) softc->x = 0;
		if(softc->x >= VGA_WIDTH) softc->x = VGA_WIDTH - 1;
		break;
	case 'd':
		softc->y = vga_param(softc, 0, 1) - 1;
		if(softc->y < 0) softc->y = 0;
		if(softc->y >= VGA_HEIGHT) softc->y = VGA_HEIGHT - 1;
		break;
	case 'J':
		switch(vga_param(softc, 0, 0)) {
		case 0:
			vga_clear_cells(softc, softc->x, softc->y, VGA_WIDTH - 1, softc->y);
			if(softc->y < VGA_HEIGHT - 1)
				vga_clear_cells(softc, 0, softc->y + 1, VGA_WIDTH - 1, VGA_HEIGHT - 1);
			break;
		case 1:
			if(softc->y > 0) vga_clear_cells(softc, 0, 0, VGA_WIDTH - 1, softc->y - 1);
			vga_clear_cells(softc, 0, softc->y, softc->x, softc->y);
			break;
		default:
			vga_clear_cells(softc, 0, 0, VGA_WIDTH - 1, VGA_HEIGHT - 1);
			break;
		}
		break;
	case 'K':
		switch(vga_param(softc, 0, 0)) {
		case 0:
			vga_clear_cells(softc, softc->x, softc->y, VGA_WIDTH - 1, softc->y);
			break;
		case 1:
			vga_clear_cells(softc, 0, softc->y, softc->x, softc->y);
			break;
		default:
			vga_clear_cells(softc, 0, softc->y, VGA_WIDTH - 1, softc->y);
			break;
		}
		break;
	case 'L':
		if(softc->y >= softc->scroll_top && softc->y <= softc->scroll_bottom)
			vga_scroll_down(softc, softc->y, softc->scroll_bottom, n);
		break;
	case 'M':
		if(softc->y >= softc->scroll_top && softc->y <= softc->scroll_bottom)
			vga_scroll_up(softc, softc->y, softc->scroll_bottom, n);
		break;
	case 'P':
		if(n > VGA_WIDTH - softc->x) n = VGA_WIDTH - softc->x;
		memmove(&softc->buffer[softc->y * VGA_WIDTH + softc->x],
			&softc->buffer[softc->y * VGA_WIDTH + softc->x + n],
			(size_t)(VGA_WIDTH - softc->x - n) * sizeof(unsigned short));
		vga_clear_cells(softc, VGA_WIDTH - n, softc->y, VGA_WIDTH - 1, softc->y);
		break;
	case 'S':
		vga_scroll_up(softc, softc->scroll_top, softc->scroll_bottom, n);
		break;
	case 'T':
		if(softc->csi_nparam <= 1)
			vga_scroll_down(softc, softc->scroll_top, softc->scroll_bottom, n);
		break;
	case 'X':
		if(n > VGA_WIDTH - softc->x) n = VGA_WIDTH - softc->x;
		vga_clear_cells(softc, softc->x, softc->y, softc->x + n - 1, softc->y);
		break;
	case '@':
		if(n > VGA_WIDTH - softc->x) n = VGA_WIDTH - softc->x;
		memmove(&softc->buffer[softc->y * VGA_WIDTH + softc->x + n],
			&softc->buffer[softc->y * VGA_WIDTH + softc->x],
			(size_t)(VGA_WIDTH - softc->x - n) * sizeof(unsigned short));
		vga_clear_cells(softc, softc->x, softc->y, softc->x + n - 1, softc->y);
		break;
	case 'm':
		vga_sgr(softc);
		break;
	case 'r':
	{
		int top	   = vga_param(softc, 0, 1) - 1;
		int bottom = vga_param(softc, 1, VGA_HEIGHT) - 1;

		if(top >= 0 && bottom < VGA_HEIGHT && top < bottom) {
			softc->scroll_top    = top;
			softc->scroll_bottom = bottom;
			softc->x	     = 0;
			softc->y	     = 0;
		}
		break;
	}
	case 's':
		softc->save_x	    = softc->x;
		softc->save_y	    = softc->y;
		softc->save_fg	    = softc->fg;
		softc->save_bg	    = softc->bg;
		softc->save_bold    = softc->bold;
		softc->save_reverse = softc->reverse;
		break;
	case 'u':
		softc->x       = softc->save_x;
		softc->y       = softc->save_y;
		softc->fg      = softc->save_fg;
		softc->bg      = softc->save_bg;
		softc->bold    = softc->save_bold;
		softc->reverse = softc->save_reverse;
		break;
	default:
		/* ignore mode set/reset, device reports, etc */
		break;
	}
}

enum {
	VGA_ESC_NONE = 0,
	VGA_ESC_ESC,
	VGA_ESC_CSI,
	VGA_ESC_CHARSET,
	VGA_ESC_STRING,
	VGA_ESC_STRING_ESC
};

static void vga_putc_locked(struct vga_softc* softc, int c) {
	c &= 0xFF;
	switch(softc->esc_state) {
	case VGA_ESC_ESC:
		softc->esc_state    = VGA_ESC_NONE;
		softc->wrap_pending = 0;
		switch(c) {
		case '[':
			softc->esc_state    = VGA_ESC_CSI;
			softc->csi_nparam   = 0;
			softc->csi_priv	    = 0;
			softc->csi_param[0] = -1;
			break;
		case ']':
		case 'P':
		case 'X':
		case '^':
		case '_':
			softc->esc_state = VGA_ESC_STRING;
			break;
		case '(':
		case ')':
		case '*':
		case '+':
		case '#':
		case '%':
			softc->esc_state = VGA_ESC_CHARSET;
			break;
		case '7':
			softc->save_x	    = softc->x;
			softc->save_y	    = softc->y;
			softc->save_fg	    = softc->fg;
			softc->save_bg	    = softc->bg;
			softc->save_bold    = softc->bold;
			softc->save_reverse = softc->reverse;
			break;
		case '8':
			softc->x       = softc->save_x;
			softc->y       = softc->save_y;
			softc->fg      = softc->save_fg;
			softc->bg      = softc->save_bg;
			softc->bold    = softc->save_bold;
			softc->reverse = softc->save_reverse;
			break;
		case 'D':
			vga_index(softc);
			break;
		case 'E':
			softc->x = 0;
			vga_index(softc);
			break;
		case 'M':
			vga_reverse_index(softc);
			break;
		case 'c':
			softc->fg	     = 7;
			softc->bg	     = 0;
			softc->bold	     = 0;
			softc->reverse	     = 0;
			softc->scroll_top    = 0;
			softc->scroll_bottom = VGA_HEIGHT - 1;
			softc->x	     = 0;
			softc->y	     = 0;
			vga_clear_cells(softc, 0, 0, VGA_WIDTH - 1, VGA_HEIGHT - 1);
			break;
		default:
			break;
		}
		goto done;
	case VGA_ESC_CSI:
		if(c >= '0' && c <= '9') {
			int i = softc->csi_nparam;

			if(softc->csi_param[i] < 0) softc->csi_param[i] = 0;
			softc->csi_param[i] = softc->csi_param[i] * 10 + (c - '0');
			if(softc->csi_param[i] > 9999) softc->csi_param[i] = 9999;
		} else if(c == ';' || c == ':') {
			if(softc->csi_nparam < 7) softc->csi_param[++softc->csi_nparam] = -1;
		} else if(c == '?' || c == '>' || c == '=' || c == '!') {
			softc->csi_priv = 1;
		} else if(c >= 0x40 && c <= 0x7E) {
			if(softc->csi_nparam == 0 && softc->csi_param[0] < 0 && !softc->csi_priv)
				softc->csi_nparam = 0;
			else
				softc->csi_nparam++;
			vga_csi(softc, c);
			softc->esc_state = VGA_ESC_NONE;
		} else if(c == 0x1B) {
			softc->esc_state = VGA_ESC_ESC;
		}
		/* ignore intermediate bytes (0x20-0x2F) and stray controls */
		goto done;
	case VGA_ESC_CHARSET:
		softc->esc_state = VGA_ESC_NONE;
		goto done;
	case VGA_ESC_STRING:
		if(c == 0x07)
			softc->esc_state = VGA_ESC_NONE;
		else if(c == 0x1B)
			softc->esc_state = VGA_ESC_STRING_ESC;
		goto done;
	case VGA_ESC_STRING_ESC:
		softc->esc_state = (c == '\\') ? VGA_ESC_NONE : VGA_ESC_STRING;
		goto done;
	}

	if(c == 0x1B) {
		softc->esc_state = VGA_ESC_ESC;
	} else if(c == '\r') {
		softc->x	    = 0;
		softc->wrap_pending = 0;
	} else if(c == '\n') {
		softc->wrap_pending = 0;
		vga_index(softc);
	} else if(c == '\t') {
		softc->wrap_pending = 0;
		softc->x	    = (softc->x + 8) & ~(8 - 1);
		if(softc->x >= VGA_WIDTH) softc->x = VGA_WIDTH - 1;
	} else if(c == '\b') {
		softc->wrap_pending = 0;
		if(softc->x > 0) softc->x--;
	} else if(c >= 0x20 && c != 0x7F) {
		if(softc->wrap_pending) {
			softc->wrap_pending = 0;
			softc->x	    = 0;
			vga_index(softc);
		}
		softc->buffer[softc->y * VGA_WIDTH + softc->x] = vga_entry(softc, c);
		vga_mark_dirty(softc, softc->y);

		if(softc->x == VGA_WIDTH - 1)
			softc->wrap_pending = 1;
		else
			softc->x++;
	}
	/* ignore other control characters (BEL, NUL, ...) */

done:
	return;
}

static void vga_putc_buffered(struct tty* tty, int c) {
	struct vga_softc* softc = tty->device->softc;
	intr_flags_t	  flags;

	flags = spinlock_lock_irqsave(&softc->lock);
	vga_putc_locked(softc, c);
	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void vga_putc(struct tty* tty, int c) {
	struct vga_softc* softc = tty->device->softc;
	intr_flags_t	  flags;

	flags = spinlock_lock_irqsave(&softc->lock);

	vga_putc_locked(softc, c);
	if(!softc->defer_flush) vga_flush_locked(softc);

	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static const struct tty_ops vga_tty_ops = {
    vga_start,
    NULL,
    NULL,
    vga_putc};

static int vga_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static void vga_thread(void* arg) {
	struct vga_softc* softc = arg;
	unsigned char	  data;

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

			vga_putc_buffered(&softc->tty, data);
			processed = 1;

			flags = spinlock_lock_irqsave(&softc->waiter_lock);
		}

		spinlock_unlock_irqrestore(&softc->waiter_lock, flags);

		vga_flush(softc);
	}
}

static int vga_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct vga_softc* softc;
	unsigned short	  cursor;
	int		  save, ok;
	int		  i;

	outb(0x3d4, 0x0f);
	save = inb(0x3d5);
	outb(0x3d5, 0xa5);
	ok = (inb(0x3d5) == 0xa5);
	outb(0x3d5, save);

	if(!ok) return -1;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	bus_space_init(&softc->space, args->locators);

	spinlock_init(&softc->lock);

	waiter_init(&softc->waiter);
	spinlock_init(&softc->waiter_lock);

	cursor	 = vga_get_cursor();
	softc->x = cursor % VGA_WIDTH;
	softc->y = cursor / VGA_WIDTH;

	softc->fg = 7; // Light gray
	softc->bg = 0; // Black

	softc->scroll_bottom = VGA_HEIGHT - 1;

	for(i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
		softc->buffer[i] = bus_space_read16(&softc->space, i);

	softc->defer_flush = 1;

	if(ttydev_init(self, &softc->tty, NULL, &vga_tty_ops, 9600) == DEVICE_ERROR) {
		free(softc);
		return -1;
	}

	softc->defer_flush = 0;
	vga_flush(softc);

	softc->tty.ws_row = VGA_HEIGHT;
	softc->tty.ws_col = VGA_WIDTH;

	thread_init(&softc->thread, softc->stack, sizeof(softc->stack), vga_thread, softc);

	return 0;
}

static void vga_enable_ints(struct device* self) {
	struct vga_softc* softc = self->softc;

	sched_add(&softc->thread);
}

static void vga_detach(struct device* self) {
	struct vga_softc* softc = self->softc;

	free(softc);
}

struct device_driver vga_driver = {
    "vga",
    vga_match,
    vga_attach,
    vga_enable_ints,
    vga_detach,
    NULL};
