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

#include "vt100.h"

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

	struct vt100   vt;
	unsigned short buffer[VGA_WIDTH * VGA_HEIGHT];

	int defer_flush;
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

/* called with softc->lock held */
static void vga_flush_locked(struct vga_softc* softc) {
	int x, y;

	for(y = 0; y < VGA_HEIGHT; y++) {
		if(!(softc->vt.dirty[y / 32] & (1U << (y % 32)))) continue;

		for(x = 0; x < VGA_WIDTH; x++)
			bus_space_write16(&softc->space, y * VGA_WIDTH + x, softc->buffer[y * VGA_WIDTH + x]);
	}

	memset(softc->vt.dirty, 0, sizeof(softc->vt.dirty));
	vt100_scroll_take(&softc->vt, NULL, NULL, NULL);

	vga_set_cursor(softc->vt.x, softc->vt.y);
}

static void vga_flush(struct vga_softc* softc) {
	intr_flags_t flags = spinlock_lock_irqsave(&softc->lock);

	vga_flush_locked(softc);

	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void vga_putc_buffered(struct tty* tty, int c) {
	struct vga_softc* softc = tty->device->softc;
	intr_flags_t	  flags;

	flags = spinlock_lock_irqsave(&softc->lock);
	vt100_putc(&softc->vt, c);
	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static void vga_putc(struct tty* tty, int c) {
	struct vga_softc* softc = tty->device->softc;
	intr_flags_t	  flags;

	flags = spinlock_lock_irqsave(&softc->lock);

	vt100_putc(&softc->vt, c);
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

	if(vbe_active) return -1;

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

	vt100_init(&softc->vt, softc->buffer, VGA_WIDTH, VGA_HEIGHT);

	cursor	    = vga_get_cursor();
	softc->vt.x = cursor % VGA_WIDTH;
	softc->vt.y = cursor / VGA_WIDTH;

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
