#include "vt100.h"

#include <string.h>

int vbe_active;

static unsigned short vt100_entry(struct vt100* vt, int c) {
	unsigned char fg = vt->fg;
	unsigned char bg = vt->bg;
	unsigned char tmp;

	if(vt->bold && fg < 8) fg |= 8;
	if(vt->reverse) {
		tmp = fg;
		fg  = bg;
		bg  = tmp & 7;
	}
	return (unsigned short)c | ((unsigned short)((bg << 4) | (fg & 0x0F)) << 8);
}

static void vt100_mark_dirty(struct vt100* vt, int y) {
	if(y < 0 || y >= vt->rows) return;

	vt->dirty[y / 32] |= 1U << (y % 32);
}

static void vt100_clear_cells(struct vt100* vt, int x0, int y0, int x1, int y1) {
	int x, y;

	for(y = y0; y <= y1; y++) {
		for(x = x0; x <= x1; x++) vt->cells[y * vt->cols + x] = vt100_entry(vt, ' ');

		vt100_mark_dirty(vt, y);
	}
}

static void vt100_note_scroll(struct vt100* vt, int top, int bottom, int delta) {
	if(delta == 0) return;

	if(vt->scroll_pending == 0) {
		vt->scroll_pending	  = 1;
		vt->scroll_delta	  = delta;
		vt->scroll_pending_top	  = top;
		vt->scroll_pending_bottom = bottom;
	} else if(vt->scroll_pending > 0 && vt->scroll_pending_top == top && vt->scroll_pending_bottom == bottom &&
		  (vt->scroll_delta == 0 || (vt->scroll_delta > 0) == (delta > 0))) {
		vt->scroll_delta += delta;
	} else {
		vt->scroll_pending = -1;
	}
}

int vt100_scroll_take(struct vt100* vt, int* top, int* bottom, int* delta) {
	int ok = vt->scroll_pending > 0 && vt->scroll_delta != 0;

	if(ok) {
		if(top != NULL) *top = vt->scroll_pending_top;
		if(bottom != NULL) *bottom = vt->scroll_pending_bottom;
		if(delta != NULL) *delta = vt->scroll_delta;
	}

	vt->scroll_pending = 0;
	vt->scroll_delta   = 0;

	return ok;
}

static void vt100_scroll_up(struct vt100* vt, int top, int bottom, int n) {
	int rows = bottom - top + 1;

	if(n > rows) n = rows;

	vt100_note_scroll(vt, top, bottom, n);

	memmove(&vt->cells[top * vt->cols], &vt->cells[(top + n) * vt->cols],
		(size_t)(rows - n) * (size_t)vt->cols * sizeof(unsigned short));

	vt100_clear_cells(vt, 0, bottom - n + 1, vt->cols - 1, bottom);

	for(; top <= bottom; top++) vt100_mark_dirty(vt, top);
}

static void vt100_scroll_down(struct vt100* vt, int top, int bottom, int n) {
	int rows = bottom - top + 1;

	if(n > rows) n = rows;

	vt100_note_scroll(vt, top, bottom, -n);

	memmove(&vt->cells[(top + n) * vt->cols], &vt->cells[top * vt->cols],
		(size_t)(rows - n) * (size_t)vt->cols * sizeof(unsigned short));

	vt100_clear_cells(vt, 0, top, vt->cols - 1, top + n - 1);

	for(; top <= bottom; top++) vt100_mark_dirty(vt, top);
}

static void vt100_index(struct vt100* vt) {
	if(vt->y == vt->scroll_bottom)
		vt100_scroll_up(vt, vt->scroll_top, vt->scroll_bottom, 1);
	else if(vt->y < vt->rows - 1)
		vt->y++;
}

static void vt100_reverse_index(struct vt100* vt) {
	if(vt->y == vt->scroll_top)
		vt100_scroll_down(vt, vt->scroll_top, vt->scroll_bottom, 1);
	else if(vt->y > 0)
		vt->y--;
}

static int vt100_param(struct vt100* vt, int i, int def) {
	if(i < vt->csi_nparam && vt->csi_param[i] >= 0) return vt->csi_param[i];
	return def;
}

static int vt100_count(struct vt100* vt, int i) {
	int n = vt100_param(vt, i, 1);

	return n < 1 ? 1 : n;
}

static void vt100_sgr(struct vt100* vt) {
	static const unsigned char cmap[8] = {0, 4, 2, 6, 1, 5, 3, 7};
	int			   i, n;

	for(i = 0; i < (vt->csi_nparam > 0 ? vt->csi_nparam : 1); i++) {
		n = vt100_param(vt, i, 0);
		if(n == 0) {
			vt->fg	    = 7;
			vt->bg	    = 0;
			vt->bold    = 0;
			vt->reverse = 0;
		} else if(n == 1)
			vt->bold = 1;
		else if(n == 7)
			vt->reverse = 1;
		else if(n == 22)
			vt->bold = 0;
		else if(n == 27)
			vt->reverse = 0;
		else if(n >= 30 && n <= 37)
			vt->fg = cmap[n - 30];
		else if(n == 39)
			vt->fg = 7;
		else if(n >= 40 && n <= 47)
			vt->bg = cmap[n - 40];
		else if(n == 49)
			vt->bg = 0;
		else if(n >= 90 && n <= 97)
			vt->fg = cmap[n - 90] | 8;
		else if(n >= 100 && n <= 107)
			vt->bg = cmap[n - 100];
		/* no underline, blink, etc */
	}
}

static void vt100_save(struct vt100* vt) {
	vt->save_x	 = vt->x;
	vt->save_y	 = vt->y;
	vt->save_fg	 = vt->fg;
	vt->save_bg	 = vt->bg;
	vt->save_bold	 = vt->bold;
	vt->save_reverse = vt->reverse;
}

static void vt100_restore(struct vt100* vt) {
	vt->x	    = vt->save_x;
	vt->y	    = vt->save_y;
	vt->fg	    = vt->save_fg;
	vt->bg	    = vt->save_bg;
	vt->bold    = vt->save_bold;
	vt->reverse = vt->save_reverse;
}

static void vt100_csi(struct vt100* vt, int c) {
	int n = vt100_count(vt, 0);

	vt->wrap_pending = 0;
	switch(c) {
	case 'A':
		vt->y -= n;
		if(vt->y < 0) vt->y = 0;
		break;
	case 'B':
	case 'e':
		vt->y += n;
		if(vt->y >= vt->rows) vt->y = vt->rows - 1;
		break;
	case 'C':
	case 'a':
		vt->x += n;
		if(vt->x >= vt->cols) vt->x = vt->cols - 1;
		break;
	case 'D':
		vt->x -= n;
		if(vt->x < 0) vt->x = 0;
		break;
	case 'E':
		vt->x = 0;
		vt->y += n;
		if(vt->y >= vt->rows) vt->y = vt->rows - 1;
		break;
	case 'F':
		vt->x = 0;
		vt->y -= n;
		if(vt->y < 0) vt->y = 0;
		break;
	case 'G':
	case '`':
		vt->x = vt100_param(vt, 0, 1) - 1;
		if(vt->x < 0) vt->x = 0;
		if(vt->x >= vt->cols) vt->x = vt->cols - 1;
		break;
	case 'H':
	case 'f':
		vt->y = vt100_param(vt, 0, 1) - 1;
		vt->x = vt100_param(vt, 1, 1) - 1;
		if(vt->y < 0) vt->y = 0;
		if(vt->y >= vt->rows) vt->y = vt->rows - 1;
		if(vt->x < 0) vt->x = 0;
		if(vt->x >= vt->cols) vt->x = vt->cols - 1;
		break;
	case 'd':
		vt->y = vt100_param(vt, 0, 1) - 1;
		if(vt->y < 0) vt->y = 0;
		if(vt->y >= vt->rows) vt->y = vt->rows - 1;
		break;
	case 'J':
		switch(vt100_param(vt, 0, 0)) {
		case 0:
			vt100_clear_cells(vt, vt->x, vt->y, vt->cols - 1, vt->y);
			if(vt->y < vt->rows - 1) vt100_clear_cells(vt, 0, vt->y + 1, vt->cols - 1, vt->rows - 1);
			break;
		case 1:
			if(vt->y > 0) vt100_clear_cells(vt, 0, 0, vt->cols - 1, vt->y - 1);
			vt100_clear_cells(vt, 0, vt->y, vt->x, vt->y);
			break;
		default:
			vt100_clear_cells(vt, 0, 0, vt->cols - 1, vt->rows - 1);
			break;
		}
		break;
	case 'K':
		switch(vt100_param(vt, 0, 0)) {
		case 0:
			vt100_clear_cells(vt, vt->x, vt->y, vt->cols - 1, vt->y);
			break;
		case 1:
			vt100_clear_cells(vt, 0, vt->y, vt->x, vt->y);
			break;
		default:
			vt100_clear_cells(vt, 0, vt->y, vt->cols - 1, vt->y);
			break;
		}
		break;
	case 'L':
		if(vt->y >= vt->scroll_top && vt->y <= vt->scroll_bottom)
			vt100_scroll_down(vt, vt->y, vt->scroll_bottom, n);
		break;
	case 'M':
		if(vt->y >= vt->scroll_top && vt->y <= vt->scroll_bottom)
			vt100_scroll_up(vt, vt->y, vt->scroll_bottom, n);
		break;
	case 'P':
		if(n > vt->cols - vt->x) n = vt->cols - vt->x;
		memmove(&vt->cells[vt->y * vt->cols + vt->x], &vt->cells[vt->y * vt->cols + vt->x + n],
			(size_t)(vt->cols - vt->x - n) * sizeof(unsigned short));
		vt100_clear_cells(vt, vt->cols - n, vt->y, vt->cols - 1, vt->y);
		break;
	case 'S':
		vt100_scroll_up(vt, vt->scroll_top, vt->scroll_bottom, n);
		break;
	case 'T':
		if(vt->csi_nparam <= 1) vt100_scroll_down(vt, vt->scroll_top, vt->scroll_bottom, n);
		break;
	case 'X':
		if(n > vt->cols - vt->x) n = vt->cols - vt->x;
		vt100_clear_cells(vt, vt->x, vt->y, vt->x + n - 1, vt->y);
		break;
	case '@':
		if(n > vt->cols - vt->x) n = vt->cols - vt->x;
		memmove(&vt->cells[vt->y * vt->cols + vt->x + n], &vt->cells[vt->y * vt->cols + vt->x],
			(size_t)(vt->cols - vt->x - n) * sizeof(unsigned short));
		vt100_clear_cells(vt, vt->x, vt->y, vt->x + n - 1, vt->y);
		break;
	case 'm':
		vt100_sgr(vt);
		break;
	case 'r':
	{
		int top	   = vt100_param(vt, 0, 1) - 1;
		int bottom = vt100_param(vt, 1, vt->rows) - 1;

		if(top >= 0 && bottom < vt->rows && top < bottom) {
			vt->scroll_top	  = top;
			vt->scroll_bottom = bottom;
			vt->x		  = 0;
			vt->y		  = 0;
		}
		break;
	}
	case 's':
		vt100_save(vt);
		break;
	case 'u':
		vt100_restore(vt);
		break;
	default:
		/* ignore mode set/reset, device reports, etc */
		break;
	}
}

enum {
	VT100_ESC_NONE = 0,
	VT100_ESC_ESC,
	VT100_ESC_CSI,
	VT100_ESC_CHARSET,
	VT100_ESC_STRING,
	VT100_ESC_STRING_ESC
};

void vt100_putc(struct vt100* vt, int c) {
	c &= 0xFF;
	switch(vt->esc_state) {
	case VT100_ESC_ESC:
		vt->esc_state	 = VT100_ESC_NONE;
		vt->wrap_pending = 0;
		switch(c) {
		case '[':
			vt->esc_state	 = VT100_ESC_CSI;
			vt->csi_nparam	 = 0;
			vt->csi_priv	 = 0;
			vt->csi_param[0] = -1;
			break;
		case ']':
		case 'P':
		case 'X':
		case '^':
		case '_':
			vt->esc_state = VT100_ESC_STRING;
			break;
		case '(':
		case ')':
		case '*':
		case '+':
		case '#':
		case '%':
			vt->esc_state = VT100_ESC_CHARSET;
			break;
		case '7':
			vt100_save(vt);
			break;
		case '8':
			vt100_restore(vt);
			break;
		case 'D':
			vt100_index(vt);
			break;
		case 'E':
			vt->x = 0;
			vt100_index(vt);
			break;
		case 'M':
			vt100_reverse_index(vt);
			break;
		case 'c':
			vt->fg		  = 7;
			vt->bg		  = 0;
			vt->bold	  = 0;
			vt->reverse	  = 0;
			vt->scroll_top	  = 0;
			vt->scroll_bottom = vt->rows - 1;
			vt->x		  = 0;
			vt->y		  = 0;
			vt100_clear_cells(vt, 0, 0, vt->cols - 1, vt->rows - 1);
			break;
		default:
			break;
		}
		return;
	case VT100_ESC_CSI:
		if(c >= '0' && c <= '9') {
			int i = vt->csi_nparam;

			if(vt->csi_param[i] < 0) vt->csi_param[i] = 0;
			vt->csi_param[i] = vt->csi_param[i] * 10 + (c - '0');
			if(vt->csi_param[i] > 9999) vt->csi_param[i] = 9999;
		} else if(c == ';' || c == ':') {
			if(vt->csi_nparam < 7) vt->csi_param[++vt->csi_nparam] = -1;
		} else if(c == '?' || c == '>' || c == '=' || c == '!') {
			vt->csi_priv = 1;
		} else if(c >= 0x40 && c <= 0x7E) {
			if(!(vt->csi_nparam == 0 && vt->csi_param[0] < 0 && !vt->csi_priv)) vt->csi_nparam++;
			vt100_csi(vt, c);
			vt->esc_state = VT100_ESC_NONE;
		} else if(c == 0x1B) {
			vt->esc_state = VT100_ESC_ESC;
		}
		/* ignore intermediate bytes (0x20-0x2F) and stray controls */
		return;
	case VT100_ESC_CHARSET:
		vt->esc_state = VT100_ESC_NONE;
		return;
	case VT100_ESC_STRING:
		if(c == 0x07)
			vt->esc_state = VT100_ESC_NONE;
		else if(c == 0x1B)
			vt->esc_state = VT100_ESC_STRING_ESC;
		return;
	case VT100_ESC_STRING_ESC:
		vt->esc_state = (c == '\\') ? VT100_ESC_NONE : VT100_ESC_STRING;
		return;
	}

	if(c == 0x1B) {
		vt->esc_state = VT100_ESC_ESC;
	} else if(c == '\r') {
		vt->x		 = 0;
		vt->wrap_pending = 0;
	} else if(c == '\n') {
		vt->wrap_pending = 0;
		vt100_index(vt);
	} else if(c == '\t') {
		vt->wrap_pending = 0;
		vt->x		 = (vt->x + 8) & ~(8 - 1);
		if(vt->x >= vt->cols) vt->x = vt->cols - 1;
	} else if(c == '\b') {
		vt->wrap_pending = 0;
		if(vt->x > 0) vt->x--;
	} else if(c >= 0x20 && c != 0x7F) {
		if(vt->wrap_pending) {
			vt->wrap_pending = 0;
			vt->x		 = 0;
			vt100_index(vt);
		}
		vt->cells[vt->y * vt->cols + vt->x] = vt100_entry(vt, c);
		vt100_mark_dirty(vt, vt->y);

		if(vt->x == vt->cols - 1)
			vt->wrap_pending = 1;
		else
			vt->x++;
	}
	/* ignore other control characters (BEL, NUL, ...) */
}

void vt100_init(struct vt100* vt, unsigned short* cells, int cols, int rows) {
	memset(vt, 0, sizeof(*vt));

	if(rows > VT100_MAX_ROWS) rows = VT100_MAX_ROWS;

	vt->cols	  = cols;
	vt->rows	  = rows;
	vt->cells	  = cells;
	vt->fg		  = 7;
	vt->bg		  = 0;
	vt->scroll_bottom = rows - 1;

	vt100_clear_cells(vt, 0, 0, cols - 1, rows - 1);
}
