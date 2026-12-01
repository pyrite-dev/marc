#include <sys/device.h>
#include <sys/spinlock.h>
#include <sys/tty.h>
#include <sys/ttydev.h>
#include <sys/font.h>

#include <stdlib.h>
#include <string.h>

#define NVFB_REG_MODE	    0x00
#define NVFB_REG_ROWBYTES   0x04
#define NVFB_REG_BASE	    0x08
#define NVFB_REG_WIDTH	    0x0c
#define NVFB_REG_HEIGHT	    0x10
#define NVFB_REG_VRAMSIZE   0x14
#define NVFB_REG_NDEPTHS    0x18
#define NVFB_REG_ID	    0x1c
#define NVFB_REG_INT_ENABLE 0x20
#define NVFB_REG_INT_STATUS 0x24
#define NVFB_REG_CLUT_INDEX 0x30
#define NVFB_REG_CLUT_DATA  0x34

#define NVFB_ID 0x51564944 /* 'QVID' */

#define NVFB_MODE_8BPP 3

struct nvfb_softc {
	struct tty tty;

	spinlock_t lock;

	volatile unsigned int*	regs;
	volatile unsigned char* screen;

	unsigned int width;
	unsigned int height;
	unsigned int row_bytes;
	unsigned int cols;
	unsigned int rows;

	unsigned char fg;
	unsigned char bg;

	int x;
	int y;
};

static unsigned int nvfb_read(struct nvfb_softc* softc, unsigned int reg) {
	return softc->regs[reg / 4];
}

static void nvfb_write(struct nvfb_softc* softc, unsigned int reg, unsigned int value) {
	softc->regs[reg / 4] = value;
}

static void nvfb_set_clut(struct nvfb_softc* softc, unsigned int index, unsigned int rgb) {
	nvfb_write(softc, NVFB_REG_CLUT_INDEX, index);
	nvfb_write(softc, NVFB_REG_CLUT_DATA, rgb);
}

static void nvfb_glyph_row(struct nvfb_softc* softc, int cx, int cy, const unsigned char* glyph, int row) {
	volatile unsigned char* dest = softc->screen + (cy * 8 + row) * softc->row_bytes + cx * 8;
	unsigned char		ink  = glyph[row];
	int			i;

	for(i = 0; i < 8; i++) dest[i] = (ink & (1 << i)) ? softc->fg : softc->bg;
}

static void nvfb_draw_glyph(struct nvfb_softc* softc, int c) {
	const unsigned char* glyph = font[c & 0x7f];
	int		     row;

	for(row = 0; row < 8; row++) nvfb_glyph_row(softc, softc->x, softc->y, glyph, row);
}

static void nvfb_clear_glyph(struct nvfb_softc* softc, int cx, int cy) {
	int row;

	for(row = 0; row < 8; row++) {
		volatile unsigned char* dest = softc->screen + (cy * 8 + row) * softc->row_bytes + cx * 8;
		int			i;

		for(i = 0; i < 8; i++) dest[i] = softc->bg;
	}
}

static void nvfb_newline(struct nvfb_softc* softc) {
	softc->x = 0;
	softc->y++;

	if(softc->y >= (int)softc->rows) {
		memmove((void*)softc->screen,
			(void*)(softc->screen + 8 * softc->row_bytes),
			(softc->height - 8) * softc->row_bytes);
		memset((void*)(softc->screen + (softc->height - 8) * softc->row_bytes),
		       softc->bg,
		       8 * softc->row_bytes);
		softc->y = (int)softc->rows - 1;
	}
}

static void nvfb_putc(struct tty* tty, int c) {
	struct nvfb_softc* softc = tty->device->softc;
	intr_flags_t	   flags = spinlock_lock_irqsave(&softc->lock);

	if(c == '\r') {
		softc->x = 0;
		spinlock_unlock_irqrestore(&softc->lock, flags);
		return;
	}

	if(c == '\n') {
		nvfb_newline(softc);
		spinlock_unlock_irqrestore(&softc->lock, flags);
		return;
	}

	if(c == '\b') {
		if(softc->x > 0) {
			softc->x--;
			nvfb_clear_glyph(softc, softc->x, softc->y);
		}
		spinlock_unlock_irqrestore(&softc->lock, flags);
		return;
	}

	if(c < ' ' || c > 126) {
		spinlock_unlock_irqrestore(&softc->lock, flags);
		return;
	}

	nvfb_draw_glyph(softc, c);

	softc->x++;
	if(softc->x >= (int)softc->cols) nvfb_newline(softc);

	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void nvfb_start(struct tty* tty) {
	unsigned char c;

	while(tty_output_getc(tty, &c)) nvfb_putc(tty, c);
}

static const struct tty_ops nvfb_tty_ops = {
    nvfb_start,
    NULL,
    NULL,
    nvfb_putc};

static int nvfb_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int nvfb_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct nvfb_softc* softc;
	paddr_t		   vram = args->locators[DEVICE_LOCATOR_ADDR];
	paddr_t		   regs = args->locators[DEVICE_LOCATOR_WADDR];

	if(vram == DEVICE_LOCATOR_UNSET || regs == DEVICE_LOCATOR_UNSET) return -1;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	spinlock_init(&softc->lock);

	softc->regs = (volatile unsigned int*)regs;

	if(nvfb_read(softc, NVFB_REG_ID) != NVFB_ID) goto fail;

	/* 8 bits per pixel, indexed through the CLUT */
	nvfb_write(softc, NVFB_REG_MODE, NVFB_MODE_8BPP);

	softc->width	 = nvfb_read(softc, NVFB_REG_WIDTH);
	softc->height	 = nvfb_read(softc, NVFB_REG_HEIGHT);
	softc->row_bytes = nvfb_read(softc, NVFB_REG_ROWBYTES);

	if(softc->width == 0 || softc->height == 0) goto fail;
	if(softc->row_bytes < softc->width) goto fail;

	softc->cols = softc->width / 8;
	softc->rows = softc->height / 8;

	softc->screen = (volatile unsigned char*)(vram + nvfb_read(softc, NVFB_REG_BASE));

	/* black background, white text */
	softc->bg = 0xff;
	softc->fg = 0x01;

	nvfb_set_clut(softc, 0, 0x001040);
	nvfb_set_clut(softc, 1, 0xffffff);

	memset((void*)softc->screen, softc->bg, softc->row_bytes * softc->height);

	if(ttydev_init(self, &softc->tty, NULL, &nvfb_tty_ops, 9600) == DEVICE_ERROR) goto fail;

	return 0;

fail:
	free(softc);
	self->softc = NULL;
	return -1;
}

static void nvfb_detach(struct device* self) {
	struct nvfb_softc* softc = self->softc;

	if(softc == NULL) return;

	ttydev_detach(self);

	free(softc);
	self->softc = NULL;
}

struct device_driver nvfb_driver = {
    "nvfb",
    nvfb_match,
    nvfb_attach,
    NULL,
    nvfb_detach,
    NULL};
