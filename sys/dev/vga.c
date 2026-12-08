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

	int x;
	int y;

	unsigned char fg;
	unsigned char bg;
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

static void vga_putc(struct tty* tty, int c) {
	struct vga_softc* softc = tty->device->softc;
	intr_flags_t	  flags = spinlock_lock_irqsave(&softc->lock);

	if(c == '\r') {
		softc->x = 0;
	} else if(c == '\n') {
		softc->y++;
	} else if(c == '\t') {
		softc->x = (softc->x + 8) & ~(8 - 1);
	} else if(c == '\b') {
		if(softc->x > 0) softc->x--;
	} else {
		unsigned short entry = (unsigned short)c | ((unsigned short)((softc->bg << 4) | (softc->fg & 0x0F)) << 8);
		bus_space_write16(&softc->space, softc->y * VGA_WIDTH + softc->x++, entry);

		if(softc->x == VGA_WIDTH) {
			softc->x = 0;
			softc->y++;
		}
	}

	if(softc->y >= VGA_HEIGHT) {
		int line = softc->y - (VGA_HEIGHT - 1);
		int i;

		for(i = line * VGA_WIDTH; i < VGA_WIDTH * VGA_HEIGHT; i++) {
			bus_space_write16(&softc->space, i - line * VGA_WIDTH, bus_space_read16(&softc->space, i));
		}

		for(i = VGA_WIDTH * (VGA_HEIGHT - line); i < VGA_WIDTH * VGA_HEIGHT; i++) {
			unsigned short entry = (unsigned short)' ' | ((unsigned short)((softc->bg << 4) | (softc->fg & 0x0F)) << 8);
			bus_space_write16(&softc->space, i, entry);
		}

		softc->y = VGA_HEIGHT - 1;
	}

	vga_set_cursor(softc->x, softc->y);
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
		intr_flags_t flags = spinlock_lock_irqsave(&softc->waiter_lock);
		while(!tty_output_getc(&softc->tty, &data)) waiter_sleep(&softc->waiter, &softc->waiter_lock, flags);
		spinlock_unlock_irqrestore(&softc->waiter_lock, flags);

		vga_putc(&softc->tty, data);
	}
}

static int vga_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct vga_softc* softc;
	unsigned short	  cursor;
	int		  save, ok;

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

	if(ttydev_init(self, &softc->tty, NULL, &vga_tty_ops, 9600) == DEVICE_ERROR) {
		free(softc);
		return -1;
	}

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
