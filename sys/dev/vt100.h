#ifndef __VT100_H__
#define __VT100_H__

#define VT100_MAX_ROWS 64

struct vt100 {
	int		cols;
	int		rows;
	unsigned short* cells; /* cols * rows, owned by backend */
	unsigned int	dirty[VT100_MAX_ROWS / 32];
	int		x;
	int		y;

	unsigned char fg;
	unsigned char bg;
	int	      bold;
	int	      reverse;
	int	      wrap_pending;

	int scroll_top;
	int scroll_bottom;
	int scroll_pending;
	int scroll_delta;
	int scroll_pending_top;
	int scroll_pending_bottom;

	int	      save_x;
	int	      save_y;
	unsigned char save_fg;
	unsigned char save_bg;
	int	      save_bold;
	int	      save_reverse;

	int esc_state;
	int csi_param[8];
	int csi_nparam;
	int csi_priv;
};

void vt100_init(struct vt100* vt, unsigned short* cells, int cols, int rows);

void vt100_putc(struct vt100* vt, int c);

int vt100_scroll_take(struct vt100* vt, int* top, int* bottom, int* delta);

extern int vbe_active;

#endif
