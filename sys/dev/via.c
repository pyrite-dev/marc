#include <sys/device.h>
#include <sys/errno.h>
#include <sys/interrupt.h>
#include <sys/bus.h>
#include <sys/rtc.h>
#include <sys/sched.h>
#include <sys/time.h>

#ifdef __m68k__
#include <machine/mac_machine.h>
#endif

#include <stdlib.h>
#include <string.h>

#include "via.h"

struct via_softc {
	bus_space_t space;

	int vector;
	int primary;

	unsigned int timer_ticks;
	unsigned int vbl_ticks;

	const struct via_intr_ops* intr_ops;
	void*			   intr_arg;
};

unsigned char via_read(struct device* via, int reg) {
	struct via_softc* softc = via->softc;

	return bus_space_read8(&softc->space, (paddr_t)reg);
}

void via_write(struct device* via, int reg, unsigned char value) {
	struct via_softc* softc = via->softc;

	bus_space_write8(&softc->space, (paddr_t)reg, value);
}

int via_intr_register(struct device* via, const struct via_intr_ops* ops, void* arg) {
	struct via_softc* softc = via->softc;

	if(softc == NULL) return -1;

	softc->intr_ops = ops;
	softc->intr_arg = arg;

	return 0;
}

static void via_interrupt(unsigned int vector, struct iregs* iregs, void* arg) {
	struct via_softc* softc = ((struct device*)arg)->softc;
	unsigned char	  ifr	= bus_space_read8(&softc->space, VIA_IFR);

	/* writing a one to a flag bit clears it; bit 7 is read-only */
	bus_space_write8(&softc->space, VIA_IFR, 0xff);

	/* Dispatch after clearing so interrupt flags raised synchronously
	   by the child are not lost. */
	if(softc->intr_ops != NULL && softc->intr_ops->irq != NULL) softc->intr_ops->irq(softc->intr_arg, ifr);

	if(ifr & VIA_INT_TIMER1) {
		softc->timer_ticks++;
		sched_tick();

		if(softc->intr_ops != NULL && softc->intr_ops->tick != NULL) softc->intr_ops->tick(softc->intr_arg);
	}

	if(ifr & VIA_INT_VBLANK) {
		softc->vbl_ticks++;
	}
}

/* Put timer 1 into free-run mode. */
static void via_timer_init(struct via_softc* softc, unsigned int count) {
	/* stop all VIA interrupts while the timer is reprogrammed */
	bus_space_write8(&softc->space, VIA_IER, 0x7f);

	/* timer 1: free-run, with the PB7 output disabled */
	bus_space_write8(&softc->space, VIA_ACR,
			 (bus_space_read8(&softc->space, VIA_ACR) & ~0x80) | VIA_ACR_TIMER1_FREERUN);

	bus_space_write8(&softc->space, VIA_T1LL, count & 0xff);
	bus_space_write8(&softc->space, VIA_T1LH, (count >> 8) & 0xff);
	bus_space_write8(&softc->space, VIA_T1CL, count & 0xff);
	bus_space_write8(&softc->space, VIA_T1CH, (count >> 8) & 0xff);

	/* discard anything that became pending while the timer was programmed */
	bus_space_write8(&softc->space, VIA_IFR, 0xff);
}

static unsigned char via_rtc_transfer(struct via_softc* softc, unsigned char command) {
	unsigned char orb   = bus_space_read8(&softc->space, VIA_ORB);
	unsigned char ddrb  = bus_space_read8(&softc->space, VIA_DDRB);
	unsigned char value = 0;
	unsigned char current;
	int	      i;

	bus_space_write8(&softc->space, VIA_DDRB, ddrb | VIA_RTC_DATA | VIA_RTC_CLK | VIA_RTC_ENB);

	orb &= ~(VIA_RTC_DATA | VIA_RTC_CLK | VIA_RTC_ENB);

	/* Shift the command out on the rising edge of the clock. */
	for(i = 7; i >= 0; i--) {
		unsigned char bit = (command >> i) & 1;

		bus_space_write8(&softc->space, VIA_ORB, orb | bit);
		bus_space_write8(&softc->space, VIA_ORB, orb | bit | VIA_RTC_CLK);
	}

	/* The data line is open-collector: release it before reading. */
	bus_space_write8(&softc->space, VIA_DDRB, ddrb & ~VIA_RTC_DATA);

	for(i = 0; i < 8; i++) {
		current = bus_space_read8(&softc->space, VIA_ORB);
		bus_space_write8(&softc->space, VIA_ORB, current & ~VIA_RTC_CLK);

		current = bus_space_read8(&softc->space, VIA_ORB);
		bus_space_write8(&softc->space, VIA_ORB, current | VIA_RTC_CLK);

		value = (unsigned char)((value << 1) | ((bus_space_read8(&softc->space, VIA_ORB) & VIA_RTC_DATA) ? 1 : 0));
	}

	bus_space_write8(&softc->space, VIA_DDRB, ddrb);
	bus_space_write8(&softc->space, VIA_ORB, orb | VIA_RTC_ENB);

	return value;
}

static unsigned long via_rtc_read_raw(struct via_softc* softc) {
	unsigned long value = 0;

	value |= (unsigned long)via_rtc_transfer(softc, 0x81);
	value |= (unsigned long)via_rtc_transfer(softc, 0x85) << 8;
	value |= (unsigned long)via_rtc_transfer(softc, 0x89) << 16;
	value |= (unsigned long)via_rtc_transfer(softc, 0x8d) << 24;

	return value;
}

static int via_rtc_gettime(struct device* self, time_t* now) {
	struct via_softc* softc = self->softc;
	unsigned long	  raw	= 0;
	unsigned long	  previous;
	intr_flags_t	  flags;
	int		  i;

	if(softc == NULL) return -ENODEV;

	flags = _intr_save();

	previous = via_rtc_read_raw(softc);

	for(i = 0; i < 3; i++) {
		raw = via_rtc_read_raw(softc);
		if(raw == previous) break;

		previous = raw;
	}

	_intr_restore(flags);

	if(i == 3) return -EIO;
	if(raw < VIA_RTC_OFFSET) return -EINVAL;

	*now = (time_t)(raw - VIA_RTC_OFFSET);

	return 0;
}

static const struct rtc_ops via_rtc_ops = {
    via_rtc_gettime,
};

static int via_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int via_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct via_softc* softc;
	unsigned int	  clock = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_CLOCK], 392000);
	unsigned int	  speed = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_SPEED], 200);
	unsigned int	  count;
	int		  vector = _intr_vector(args->locators[DEVICE_LOCATOR_IRQ]);

	if(speed == 0) return -1;

	count = clock / speed;

	if(count == 0 || count > 65535) return -1;
	if(vector < 0) return -1;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));
	softc->vector = vector;

	bus_space_init(&softc->space, args->locators);
#ifdef __m68k__
	softc->primary = (softc->space.addr == mac68k_machine.via_addr);
#else
	softc->primary = 1;
#endif

	via_timer_init(softc, count);

	hz = clock / count;

#ifdef __m68k__
	if(softc->primary &&
	   (mac68k_machine.adb == MAC68K_ADB_MACKBD || mac68k_machine.adb == MAC68K_ADB_DIRECT))
		rtc_register(self, &via_rtc_ops);
#else
	rtc_register(self, &via_rtc_ops);
#endif

	return 0;
}

static void via_enable_ints(struct device* self) {
	struct via_softc* softc = self->softc;
	unsigned char	  mask = VIA_IER_SET | VIA_INT_TIMER1 | VIA_INT_VBLANK;

	if(!softc->primary) {
		bus_space_write8(&softc->space, VIA_IER, 0x7f);
		return;
	}

#ifdef __m68k__
	if(mac68k_machine.adb == MAC68K_ADB_MACKBD || mac68k_machine.adb == MAC68K_ADB_DIRECT)
		mask |= VIA_INT_KBRDY;
#else
	mask |= VIA_INT_KBRDY;
#endif

	intr_register(softc->vector, via_interrupt, self);
	intr_enable(softc->vector);

	bus_space_write8(&softc->space, VIA_IER, mask);
}

static void via_detach(struct device* self) {
	struct via_softc* softc = self->softc;

	if(softc == NULL) return;

	bus_space_write8(&softc->space, VIA_IER, 0x7f); /* writing without bit 7 clears enables */
	intr_disable(softc->vector);
	intr_unregister(softc->vector);

	free(softc);
	self->softc = NULL;
}

#ifdef __m68k__
static void via_scan(struct device* self) {
	paddr_t locators[DEVICE_LOCATOR_COUNT];
	int	i;

	if(!((struct via_softc*)self->softc)->primary) return;

	for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = DEVICE_LOCATOR_UNSET;

	if(mac68k_machine.adb == MAC68K_ADB_DIRECT ||
	   mac68k_machine.adb == MAC68K_ADB_EGRET ||
	   mac68k_machine.adb == MAC68K_ADB_CUDA)
		device_attach_any(self, "adb", locators);
	else if(mac68k_machine.adb == MAC68K_ADB_MACKBD)
		device_attach_any(self, "mackbd", locators);
}
#else
#define via_scan NULL
#endif

struct device_driver via_driver = {
    "via",
    via_match,
    via_attach,
    via_enable_ints,
    via_detach,
    via_scan};
