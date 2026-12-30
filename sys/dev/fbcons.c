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
#include <sys/fbdev.h>

#include "fb.h"
#include "vt100.h"
#include "logo_marcus.h"

#include <stdlib.h>
#include <string.h>

struct fbcons_softc {
	struct tty tty;

	struct device*	     fb;
	struct fb_transport* transport;
	spinlock_t	     lock;

	waiter_t   waiter;
	spinlock_t waiter_lock;

	thread_t      thread;
	unsigned char stack[4096];

	int		     bytes_per_pixel; /* bpp / 8, 0 for sub-byte bpp */
	int		     cell_bytes;      /* bytes per cell row, bpp >= 8 */
	int		     cell_w;
	int		     cell_h;
	int		     font_w;
	int		     font_h;
	const unsigned char* font;
	unsigned int	     packed[16];
	union {
		unsigned char glyph1[128][16][4];
		unsigned int  glyph8[128][16][2];
	} glyph;

	struct vt100	vt;
	unsigned short* cells;
	unsigned short* prev; /* cells as last flushed, for dirty span */
	unsigned char*	line;
	int		cursor_x;
	int		cursor_y;
	int		cursor_shown;
	int		logo_rows;
	unsigned int	logo_pix[LOGO_MARCUS_COLORS];
	int		defer_flush;
	int		suspended; /* fb grabbed by userland (X) */
};

static void fbcons_clear(struct fbcons_softc* softc);

static unsigned int fbcons_pack(struct fb_transport* transport, int r, int g, int b) {
	if(transport->bpp == 1) return (r || g || b) ? 1 : 0;

	return ((unsigned int)(r >> (8 - transport->red_mask_size)) << transport->red_mask_pos) |
	       ((unsigned int)(g >> (8 - transport->green_mask_size)) << transport->green_mask_pos) |
	       ((unsigned int)(b >> (8 - transport->blue_mask_size)) << transport->blue_mask_pos);
}

static unsigned char fbcons_pixel_byte(unsigned int pixel, int bytes, int i) {
#ifdef __LITTLE_ENDIAN__
	return (unsigned char)(pixel >> (8 * i));
#else
	return (unsigned char)(pixel >> (8 * (bytes - 1 - i)));
#endif
}

static const unsigned char fbcons_rgb[16][3] = {
    {0, 0, 0}, {0, 0, 170}, {0, 170, 0}, {0, 170, 170}, {170, 0, 0}, {170, 0, 170}, {170, 85, 0}, {170, 170, 170}, {85, 85, 85}, {85, 85, 255}, {85, 255, 85}, {85, 255, 255}, {255, 85, 85}, {255, 85, 255}, {255, 255, 85}, {255, 255, 255}};

/* glyph bit for cell column x, scaled from font_w to cell_w */
static int fbcons_glyph_bit(struct fbcons_softc* softc, unsigned char bits, int x) {
	if(softc->font_w == softc->cell_w) return (bits >> x) & 1;
	return (bits >> (x * softc->font_w / softc->cell_w)) & 1;
}

static unsigned int fbcons_palette_index(const struct fb_transport* transport, int r, int g, int b) {
	unsigned int best     = 0;
	unsigned int bestdist = 0xffffffffU;
	unsigned int i;

	for(i = 0; i < transport->palette_size; i++) {
		int	     dr	  = (int)transport->palette[i][0] - r;
		int	     dg	  = (int)transport->palette[i][1] - g;
		int	     db	  = (int)transport->palette[i][2] - b;
		unsigned int dist = (unsigned int)(dr * dr + dg * dg + db * db);

		if(dist < bestdist) {
			bestdist = dist;
			best	 = i;
			if(dist == 0) break;
		}
	}

	return best;
}

static unsigned int fbcons_logo_pixel(struct fbcons_softc* softc, int idx, int x, int y) {
	static const unsigned char bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	struct fb_transport*	   transport   = softc->transport;
	int			   r	       = logo_marcus_palette[idx][0];
	int			   g	       = logo_marcus_palette[idx][1];
	int			   b	       = logo_marcus_palette[idx][2];

	if(transport->bpp >= 16) return fbcons_pack(transport, r, g, b);

	if(transport->bpp < 8) {
		int levels = (1 << transport->bpp) - 1;
		int lum	   = (r * 77 + g * 150 + b * 29) >> 8;

		if(transport->palette != NULL && transport->palette_size != 0) {
			int t = lum + ((int)bayer[y % 4][x % 4] * 2 - 15) * 255 / (30 * levels);

			if(t < 0) t = 0;
			if(t > 255) t = 255;
			return fbcons_palette_index(transport, t, t, t);
		}

		{
			int v = (lum * levels * 16 + bayer[y % 4][x % 4] * 255) / (255 * 16);

			return (unsigned int)(v > levels ? levels : v);
		}
	}

	if(transport->palette != NULL && transport->palette_size != 0) return fbcons_palette_index(transport, r, g, b);
	if(transport->set_palette != NULL) return (unsigned int)(16 + idx);

	{
		unsigned int best     = 0;
		unsigned int bestdist = 0xffffffffU;
		int	     i;

		for(i = 0; i < 16; i++) {
			int	     dr	  = (int)fbcons_rgb[i][0] - r;
			int	     dg	  = (int)fbcons_rgb[i][1] - g;
			int	     db	  = (int)fbcons_rgb[i][2] - b;
			unsigned int dist = (unsigned int)(dr * dr + dg * dg + db * db);

			if(dist < bestdist) {
				bestdist = dist;
				best	 = (unsigned int)i;
			}
		}
		return best;
	}
}

static void fbcons_draw_logo(struct fbcons_softc* softc) {
	struct fb_transport* transport = softc->transport;
	int		     x, y, i;

	if(softc->logo_rows == 0) return;

	if(transport->bpp == 8 && transport->palette == NULL && transport->set_palette != NULL) {
		for(i = 0; i < LOGO_MARCUS_COLORS; i++)
			transport->set_palette(softc->fb, 16 + i, logo_marcus_palette[i][0],
					       logo_marcus_palette[i][1], logo_marcus_palette[i][2]);
	}

	if(transport->bpp >= 8)
		for(i = 0; i < LOGO_MARCUS_COLORS; i++) softc->logo_pix[i] = fbcons_logo_pixel(softc, i, 0, 0);

	for(y = 0; y < LOGO_MARCUS_HEIGHT; y++) {
		unsigned int len;

		if(transport->bpp < 8) {
			int ppb = 8 / transport->bpp;

			len = (unsigned int)((LOGO_MARCUS_WIDTH * transport->bpp + 7) / 8);
			memset(softc->line, 0, len);
			for(x = 0; x < LOGO_MARCUS_WIDTH; x++) {
				unsigned int pixel = fbcons_logo_pixel(softc, logo_marcus_data[y * LOGO_MARCUS_WIDTH + x], x, y);
				int	     shift = 8 - transport->bpp * ((x % ppb) + 1);

				softc->line[x / ppb] |= (unsigned char)((pixel & ((1U << transport->bpp) - 1U)) << shift);
			}
		} else {
			len = (unsigned int)LOGO_MARCUS_WIDTH * (unsigned int)softc->bytes_per_pixel;
			for(x = 0; x < LOGO_MARCUS_WIDTH; x++) {
				unsigned int pixel = softc->logo_pix[logo_marcus_data[y * LOGO_MARCUS_WIDTH + x]];

				for(i = 0; i < softc->bytes_per_pixel; i++)
					softc->line[x * softc->bytes_per_pixel + i] =
					    fbcons_pixel_byte(pixel, softc->bytes_per_pixel, i);
			}
		}

		if(transport->write(softc->fb, (unsigned int)y * (unsigned int)transport->pitch, softc->line, len) != 0) return;
	}
}

static int fbcons_render_span(struct fbcons_softc* softc, int cy, int x0, int x1, int cursor_x) {
	struct fb_transport* transport	= softc->transport;
	int		     cell_bytes = softc->cell_bytes;
	int		     scale	= softc->cell_h / softc->font_h;
	unsigned int	     line_len	= (unsigned int)(x1 - x0 + 1) * (unsigned int)cell_bytes;
	unsigned int	     xoff	= (unsigned int)x0 * (unsigned int)cell_bytes;
	unsigned int	     pitch	= (unsigned int)transport->pitch;
	int		     cx, fy, dup, x, i;

	for(cx = x0; cx <= x1; cx++) {
		unsigned short cell    = softc->cells[cy * softc->vt.cols + cx];
		unsigned char  c       = (unsigned char)cell;
		int	       fg_i    = (cell >> 8) & 0x0f;
		int	       bg_i    = (cell >> 12) & 0x07;
		unsigned int   fg      = softc->packed[fg_i];
		unsigned int   bg      = softc->packed[bg_i];
		int	       is_cur  = cx == cursor_x;
		unsigned char* cellout = softc->line + (unsigned int)(cx - x0) * (unsigned int)cell_bytes;

		if(c >= 128) c = '?';
		if(is_cur && fg == bg) fg = softc->packed[fg_i ^ 0x0f];

		if(transport->bpp < 8 && softc->cell_w != 8) {
			int ppb	     = 8 / transport->bpp;
			int px_start = (x0 * softc->cell_w * transport->bpp / 8) * ppb;
			int px_end   = (((x1 + 1) * softc->cell_w - 1) * transport->bpp / 8 + 1) * ppb - 1;
			int px;

			line_len = (unsigned int)(px_end - px_start + 1) / (unsigned int)ppb;
			xoff	 = (unsigned int)px_start / (unsigned int)ppb;
			memset(softc->line, 0, (size_t)line_len * (size_t)softc->cell_h);

			for(px = px_start; px <= px_end; px++) {
				int	       pcx   = px / softc->cell_w;
				unsigned short pcell = pcx < softc->vt.cols ? softc->cells[cy * softc->vt.cols + pcx] : 0x0700;
				unsigned char  pc    = (unsigned char)pcell;
				unsigned int   pfg   = softc->packed[(pcell >> 8) & 0x0f];
				unsigned int   pbg   = softc->packed[(pcell >> 12) & 0x07];
				int	       pcur  = pcx == cursor_x;
				unsigned int   mask  = (1U << transport->bpp) - 1U;
				int	       shift = 8 - transport->bpp * ((px % ppb) + 1);

				if(pc >= 128) pc = '?';
				if(pcur && pfg == pbg) pfg = softc->packed[((pcell >> 8) & 0x0f) ^ 0x0f];

				for(fy = 0; fy < softc->font_h; fy++) {
					unsigned char  bits  = softc->font[pc * softc->font_h + fy];
					unsigned int   pixel = fbcons_glyph_bit(softc, bits, px % softc->cell_w) ? pfg : pbg;
					unsigned char* out;

					if(pcur && fy * scale >= softc->cell_h - 2) pixel = pfg;

					out = softc->line + (unsigned int)(fy * scale) * line_len +
					      (unsigned int)(px - px_start) / (unsigned int)ppb;
					for(dup = 0; dup < scale; dup++) out[(unsigned int)dup * line_len] |= (unsigned char)((pixel & mask) << shift);
				}
			}
			break;
		} else if(transport->bpp == 1) {
			unsigned int combo = ((fg & 1U) << 1) | (bg & 1U);

			for(fy = 0; fy < softc->font_h; fy++) {
				unsigned char  val;
				unsigned char* out = cellout + (unsigned int)(fy * scale) * line_len;

				if(is_cur && fy * scale >= softc->cell_h - 2)
					val = (fg & 1U) ? 0xff : 0x00;
				else
					val = softc->glyph.glyph1[c][fy][combo];

				for(dup = 0; dup < scale; dup++) out[(unsigned int)dup * line_len] = val;
			}
		} else if(transport->bpp < 8) {
			int	     ppb  = 8 / transport->bpp; /* pixels per byte */
			unsigned int mask = (1U << transport->bpp) - 1U;

			for(fy = 0; fy < softc->font_h; fy++) {
				unsigned char  bits = softc->font[c * softc->font_h + fy];
				unsigned char  pixels[4];
				unsigned char* out = cellout + (unsigned int)(fy * scale) * line_len;

				if(is_cur && fy * scale >= softc->cell_h - 2) bits = 0xff;

				memset(pixels, 0, sizeof(pixels));
				for(x = 0; x < softc->cell_w; x++) {
					unsigned int pixel = fbcons_glyph_bit(softc, bits, x) ? fg : bg;
					int	     shift = 8 - transport->bpp * ((x % ppb) + 1);

					pixels[x / ppb] |= (unsigned char)((pixel & mask) << shift);
				}

				for(dup = 0; dup < scale; dup++) {
					memcpy(out, pixels, (size_t)cell_bytes);
					out += line_len;
				}
			}
		} else if(softc->bytes_per_pixel == 1 && softc->cell_w == 8) {
			unsigned int fg32 = (fg & 0xffU) * 0x01010101U;
			unsigned int bg32 = (bg & 0xffU) * 0x01010101U;
			unsigned int diff = fg32 ^ bg32;

			for(fy = 0; fy < softc->font_h; fy++) {
				unsigned int   w0, w1;
				unsigned char* out = cellout + (unsigned int)(fy * scale) * line_len;

				if(is_cur && fy * scale >= softc->cell_h - 2) {
					w0 = fg32;
					w1 = fg32;
				} else {
					w0 = bg32 ^ (diff & softc->glyph.glyph8[c][fy][0]);
					w1 = bg32 ^ (diff & softc->glyph.glyph8[c][fy][1]);
				}

				for(dup = 0; dup < scale; dup++) {
					memcpy(out, &w0, 4);
					memcpy(out + 4, &w1, 4);
					out += line_len;
				}
			}
		} else {
			for(fy = 0; fy < softc->font_h; fy++) {
				unsigned char  bits = softc->font[c * softc->font_h + fy];
				unsigned char  pixels[64];
				unsigned char* out = cellout + (unsigned int)(fy * scale) * line_len;

				if(is_cur && fy * scale >= softc->cell_h - 2) bits = 0xff;

				for(x = 0; x < softc->cell_w; x++) {
					unsigned int pixel = bg ^ ((fg ^ bg) & (0U - (unsigned int)fbcons_glyph_bit(softc, bits, x)));

					for(i = 0; i < softc->bytes_per_pixel; i++)
						pixels[x * softc->bytes_per_pixel + i] = fbcons_pixel_byte(pixel, softc->bytes_per_pixel, i);
				}

				for(dup = 0; dup < scale; dup++) {
					memcpy(out, pixels, (size_t)cell_bytes);
					out += line_len;
				}
			}
		}
	}

	for(dup = 0; dup < softc->cell_h; dup++) {
		unsigned int off = (unsigned int)((cy + softc->logo_rows) * softc->cell_h + dup) * pitch + xoff;

		if(transport->write(softc->fb, off, softc->line + (unsigned int)dup * line_len, line_len) != 0) return -1;
	}

	return 0;
}

static void fbcons_flush_locked(struct fbcons_softc* softc) {
	int x, y;
	int old_cursor_shown, old_cursor_x, old_cursor_y;
	int cursor_moved, old_cursor_erased, new_cursor_drawn = 0;
	int scroll_delta  = 0;
	int scroll_top	  = 0;
	int scroll_bottom = 0;
	int scroll_pending;

	if(softc->suspended) return;
	scroll_pending = vt100_scroll_take(&softc->vt, &scroll_top, &scroll_bottom, &scroll_delta);

	if(scroll_pending && softc->transport->copy != NULL) {
		int	     amount    = scroll_delta < 0 ? -scroll_delta : scroll_delta;
		int	     rows      = scroll_bottom - scroll_top + 1;
		unsigned int row_bytes = (unsigned int)softc->cell_h * (unsigned int)softc->transport->pitch;
		unsigned int dst_off;
		unsigned int src_off;
		unsigned int len;

		if(amount > 0 && amount < rows && scroll_top >= 0 && scroll_bottom < softc->vt.rows) {
			if(softc->cursor_shown) {
				if(fbcons_render_span(softc, softc->cursor_y, softc->cursor_x, softc->cursor_x, -1) != 0) return;
				softc->cursor_shown = 0;
			}

			if(scroll_delta > 0) {
				dst_off = (unsigned int)(scroll_top + softc->logo_rows) * row_bytes;
				src_off = (unsigned int)(scroll_top + amount + softc->logo_rows) * row_bytes;
			} else {
				dst_off = (unsigned int)(scroll_top + amount + softc->logo_rows) * row_bytes;
				src_off = (unsigned int)(scroll_top + softc->logo_rows) * row_bytes;
			}

			len = (unsigned int)(rows - amount) * row_bytes;

			if(softc->transport->copy(softc->fb, dst_off, src_off, len) == 0) {
				if(scroll_delta > 0) {
					memmove(&softc->prev[(size_t)scroll_top * softc->vt.cols],
						&softc->prev[(size_t)(scroll_top + amount) * softc->vt.cols],
						(size_t)(rows - amount) * (size_t)softc->vt.cols * sizeof(unsigned short));
				} else {
					memmove(&softc->prev[(size_t)(scroll_top + amount) * softc->vt.cols],
						&softc->prev[(size_t)scroll_top * softc->vt.cols],
						(size_t)(rows - amount) * (size_t)softc->vt.cols * sizeof(unsigned short));
				}
			}
		}
	}

	old_cursor_shown  = softc->cursor_shown;
	old_cursor_x	  = softc->cursor_x;
	old_cursor_y	  = softc->cursor_y;
	cursor_moved	  = !old_cursor_shown || old_cursor_x != softc->vt.x || old_cursor_y != softc->vt.y;
	old_cursor_erased = !old_cursor_shown;

	for(y = 0; y < softc->vt.rows; y++) {
		int x0		= -1;
		int x1		= -1;
		int include_new = 0;

		if(!(softc->vt.dirty[y / 32] & (1U << (y % 32)))) continue;

		/* dirty span: only cells that changed since last flush */
		for(x = 0; x < softc->vt.cols; x++) {
			if(softc->cells[y * softc->vt.cols + x] == softc->prev[y * softc->vt.cols + x]) continue;
			if(x0 < 0) x0 = x;
			x1 = x;
		}

		if(x0 < 0) {
			softc->vt.dirty[y / 32] &= ~(1U << (y % 32));
			continue;
		}

		if(y == softc->vt.y) {
			if(softc->vt.x >= x0 && softc->vt.x <= x1) {
				include_new = 1;
			} else if(cursor_moved && softc->vt.x >= x0 - 2 && softc->vt.x <= x1 + 2) {
				include_new = 1;
			}
			if(include_new) {
				if(softc->vt.x < x0) x0 = softc->vt.x;
				if(softc->vt.x > x1) x1 = softc->vt.x;
			}
		}

		if(old_cursor_shown && cursor_moved && y == old_cursor_y) {
			if(old_cursor_x >= x0 - 2 && old_cursor_x <= x1 + 2) {
				if(old_cursor_x < x0) x0 = old_cursor_x;
				if(old_cursor_x > x1) x1 = old_cursor_x;
				old_cursor_erased = 1;
			}
		}

		if(fbcons_render_span(softc, y, x0, x1, include_new ? softc->vt.x : -1) != 0) return;
		if(include_new) new_cursor_drawn = 1;

		memcpy(&softc->prev[y * softc->vt.cols + x0], &softc->cells[y * softc->vt.cols + x0],
		       (size_t)(x1 - x0 + 1) * sizeof(unsigned short));

		softc->vt.dirty[y / 32] &= ~(1U << (y % 32));
	}

	if(old_cursor_shown && cursor_moved && !old_cursor_erased) {
		if(fbcons_render_span(softc, old_cursor_y, old_cursor_x, old_cursor_x, -1) != 0) return;
	}

	if(new_cursor_drawn) {
		softc->cursor_x	    = softc->vt.x;
		softc->cursor_y	    = softc->vt.y;
		softc->cursor_shown = 1;
		return;
	}

	if(!cursor_moved) return;

	if(fbcons_render_span(softc, softc->vt.y, softc->vt.x, softc->vt.x, softc->vt.x) == 0) {
		softc->cursor_x	    = softc->vt.x;
		softc->cursor_y	    = softc->vt.y;
		softc->cursor_shown = 1;
	}
}

static void fbcons_suspend(void* arg, int suspend) {
	struct fbcons_softc* softc = arg;
	intr_flags_t	     flags;
	int		     i;

	flags = spinlock_lock_irqsave(&softc->lock);
	if(suspend) {
		softc->suspended = 1;
		spinlock_unlock_irqrestore(&softc->lock, flags);
		return;
	}
	softc->suspended = 0;
	/* screen was overwritten while grabbed: full redraw */
	if(softc->transport->bpp == 8 && softc->transport->set_palette != NULL && softc->transport->palette == NULL) {
		for(i = 0; i < 16; i++) softc->transport->set_palette(softc->fb, i, fbcons_rgb[i][0], fbcons_rgb[i][1], fbcons_rgb[i][2]);
	}
	fbcons_clear(softc);
	fbcons_draw_logo(softc);
	memset(softc->prev, 0xff, sizeof(unsigned short) * (size_t)softc->vt.cols * (size_t)softc->vt.rows);
	for(i = 0; i < (int)(sizeof(softc->vt.dirty) / sizeof(softc->vt.dirty[0])); i++) softc->vt.dirty[i] = ~0U;
	softc->cursor_shown = 0;
	{
		int top, bottom, delta;
		vt100_scroll_take(&softc->vt, &top, &bottom, &delta);
	}
	fbcons_flush_locked(softc);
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

static void fbcons_clear(struct fbcons_softc* softc) {
	struct fb_transport* transport = softc->transport;
	unsigned int	     pitch     = (unsigned int)transport->pitch;
	unsigned int	     chunk     = pitch * (unsigned int)softc->cell_h;
	unsigned int	     total     = pitch * (unsigned int)transport->height;
	unsigned int	     off;
	unsigned int	     i;

	if(transport->bpp < 8) {
		unsigned int ppb = 8U / (unsigned int)transport->bpp;
		unsigned int val = 0;

		for(i = 0; i < ppb; i++) val = (val << transport->bpp) | (softc->packed[0] & ((1U << transport->bpp) - 1U));
		memset(softc->line, (int)val, chunk);
	} else {
		for(i = 0; i < chunk; i++)
			softc->line[i] = fbcons_pixel_byte(softc->packed[0], softc->bytes_per_pixel, (int)(i % (unsigned int)softc->bytes_per_pixel));
	}

	for(off = 0; off < total; off += chunk) {
		unsigned int len = total - off < chunk ? total - off : chunk;

		if(transport->write(softc->fb, off, softc->line, len) != 0) break;
	}
}

static int fbcons_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct fbcons_softc* softc;
	int		     i;
	int		     h;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->fb	 = parent;
	softc->transport = parent->softc;
	fb_cons_register(parent, fbcons_suspend, softc);
	softc->bytes_per_pixel = softc->transport->bpp / 8;

	/* this is intentionally using screen height */
	h = softc->transport->cell_h == 0 ? softc->transport->height : softc->transport->cell_h;

	if(h % 10 == 0) {
		int cell_h    = softc->transport->cell_h == 0 ? 10 : softc->transport->cell_h;
		int scale     = cell_h / 10;
		softc->cell_w = 6 * scale;
		softc->cell_h = 10 * scale;
		softc->font_w = 6;
		softc->font_h = 10;
		softc->font   = (const unsigned char*)font6x10;
	} else if(h % 16 == 0) {
		int cell_h    = softc->transport->cell_h == 0 ? 16 : softc->transport->cell_h;
		int scale     = cell_h / 16;
		softc->cell_w = 8 * scale;
		softc->cell_h = 16 * scale;
		softc->font_w = 8;
		softc->font_h = 16;
		softc->font   = (const unsigned char*)font8x16;
	} else {
		int cell_h    = softc->transport->cell_h == 0 ? 8 : softc->transport->cell_h;
		int scale     = cell_h / 8;
		softc->cell_w = 8 * scale;
		softc->cell_h = 8 * scale;
		softc->font_w = 8;
		softc->font_h = 8;
		softc->font   = (const unsigned char*)font8x8;
	}
	softc->cell_bytes = softc->transport->bpp < 8 ? softc->transport->bpp : softc->cell_w * softc->bytes_per_pixel;

	if(softc->transport->bpp < 16 && softc->transport->palette != NULL && softc->transport->palette_size != 0) {
		for(i = 0; i < 16; i++)
			softc->packed[i] = fbcons_palette_index(softc->transport, fbcons_rgb[i][0], fbcons_rgb[i][1], fbcons_rgb[i][2]);
	} else {
		for(i = 0; i < 16; i++) {
			if(softc->transport->bpp == 8) {
				softc->packed[i] = (unsigned int)i;
				if(softc->transport->set_palette != NULL)
					softc->transport->set_palette(parent, i, fbcons_rgb[i][0], fbcons_rgb[i][1], fbcons_rgb[i][2]);
			} else if(softc->transport->bpp < 8) {
				/* no palette to consult: index is the colour */
				softc->packed[i] = (unsigned int)i & ((1U << softc->transport->bpp) - 1U);
			} else {
				softc->packed[i] = fbcons_pack(softc->transport, fbcons_rgb[i][0], fbcons_rgb[i][1], fbcons_rgb[i][2]);
			}
		}
	}

	if(softc->transport->bpp == 1) {
		int c, fy, combo;

		for(c = 0; c < 128; c++) {
			for(fy = 0; fy < softc->font_h; fy++) {
				unsigned char bits = softc->font[c * softc->font_h + fy];
				unsigned char rev  = 0;
				int	      x;

				for(x = 0; x < 8; x++)
					if(fbcons_glyph_bit(softc, bits, x)) rev |= (unsigned char)(1U << (7 - x));

				for(combo = 0; combo < 4; combo++) {
					int	      fg = (combo >> 1) & 1;
					int	      bg = combo & 1;
					unsigned char val;

					if(fg == bg)
						val = bg ? 0xff : 0x00;
					else if(fg)
						val = rev;
					else
						val = (unsigned char)~rev;

					softc->glyph.glyph1[c][fy][combo] = val;
				}
			}
		}
	} else if(softc->transport->bpp == 8) {
		int c, fy, x;

		for(c = 0; c < 128; c++) {
			for(fy = 0; fy < softc->font_h; fy++) {
				unsigned char* p    = (unsigned char*)&softc->glyph.glyph8[c][fy][0];
				unsigned char  bits = softc->font[c * softc->font_h + fy];

				for(x = 0; x < softc->cell_w; x++) p[x] = fbcons_glyph_bit(softc, bits, x) ? 0xff : 0x00;
			}
		}
	}

	softc->cells = malloc(sizeof(unsigned short) * (size_t)(softc->transport->width / softc->cell_w) *
			      (size_t)(softc->transport->height / softc->cell_h));
	softc->prev  = malloc(sizeof(unsigned short) * (size_t)(softc->transport->width / softc->cell_w) *
			      (size_t)(softc->transport->height / softc->cell_h));
	if(softc->cells == NULL || softc->prev == NULL) {
		free(softc->cells);
		free(softc->prev);
		free(softc);
		return -1;
	}

	softc->line = malloc((size_t)softc->transport->pitch * (size_t)softc->cell_h);
	if(softc->line == NULL) {
		free(softc->cells);
		free(softc->prev);
		free(softc);
		return -1;
	}

	softc->logo_rows = (LOGO_MARCUS_HEIGHT + softc->cell_h - 1) / softc->cell_h;
	if(softc->transport->width < LOGO_MARCUS_WIDTH ||
	   softc->transport->height / softc->cell_h - softc->logo_rows < 8)
		softc->logo_rows = 0;

	fbcons_clear(softc);
	fbcons_draw_logo(softc);

	memset(softc->prev, 0xff,
	       sizeof(unsigned short) * (size_t)(softc->transport->width / softc->cell_w) *
		   (size_t)(softc->transport->height / softc->cell_h));

	vt100_init(&softc->vt, softc->cells, softc->transport->width / softc->cell_w,
		   softc->transport->height / softc->cell_h - softc->logo_rows);

	spinlock_init(&softc->lock);
	waiter_init(&softc->waiter);
	spinlock_init(&softc->waiter_lock);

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
