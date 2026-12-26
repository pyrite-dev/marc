#include <sys/device.h>
#include <sys/cons.h>

#include <machine/mac_machine.h>

#include <stddef.h>
#include <stdio.h>

static int mainbus_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int mainbus_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	snprintf(self->desc, sizeof(self->desc), "%s", mac68k_machine.name);

	return 0;
}

static void mainbus_clear(paddr_t* locators) {
	int i;

	for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = DEVICE_LOCATOR_UNSET;
}

static void mainbus_scan(struct device* self) {
	paddr_t locators[DEVICE_LOCATOR_COUNT];

	if(mac68k_machine.model == MAC68K_MODEL_UNSUPPORTED) {
		kprintf("mainbus: unsupported Macintosh model\r\n");
		return;
	}

	mainbus_clear(locators);
	locators[DEVICE_LOCATOR_ADDR]	= mac68k_machine.via_addr;
	locators[DEVICE_LOCATOR_STRIDE] = mac68k_machine.via_stride;
	locators[DEVICE_LOCATOR_IRQ]	= mac68k_machine.via_irq;
	locators[DEVICE_LOCATOR_SPEED]	= mac68k_machine.via_speed;
	locators[DEVICE_LOCATOR_CLOCK]	= mac68k_machine.via_clock;
	device_attach_any(self, "via", locators);

	mainbus_clear(locators);
	device_attach_any(self, "macfb", locators);

	if(mac68k_machine.scc_addr != 0) {
		mainbus_clear(locators);
		locators[DEVICE_LOCATOR_ADDR]  = mac68k_machine.scc_addr;
		locators[DEVICE_LOCATOR_WADDR] = mac68k_machine.scc_waddr;
		locators[DEVICE_LOCATOR_IRQ]   = mac68k_machine.scc_irq;
		locators[DEVICE_LOCATOR_CLOCK] = mac68k_machine.scc_clock;
		locators[DEVICE_LOCATOR_BAUD]  = mac68k_machine.scc_baud;
		device_attach_any(self, "scc", locators);
	}

	if(mac68k_machine.ncr_addr != 0) {
		mainbus_clear(locators);
		locators[DEVICE_LOCATOR_ADDR]	= mac68k_machine.ncr_addr;
		locators[DEVICE_LOCATOR_WADDR]	= mac68k_machine.ncr_waddr;
		locators[DEVICE_LOCATOR_STRIDE] = mac68k_machine.ncr_stride;
		device_attach_any(self, "ncr", locators);
	}

	if(mac68k_machine.esp_addr != 0) {
		mainbus_clear(locators);
		locators[DEVICE_LOCATOR_ADDR]	= mac68k_machine.esp_addr;
		locators[DEVICE_LOCATOR_WADDR]	= mac68k_machine.esp_pdma;
		locators[DEVICE_LOCATOR_STRIDE] = 16;
		device_attach_any(self, "esp", locators);
	}

	if(mac68k_machine.iwm_addr != 0) {
		mainbus_clear(locators);
		locators[DEVICE_LOCATOR_ADDR]	= mac68k_machine.iwm_addr;
		locators[DEVICE_LOCATOR_STRIDE] = mac68k_machine.iwm_stride;
		device_attach_any(self, "iwm", locators);
	}

	if(mac68k_machine.nubus) {
		mainbus_clear(locators);
		device_attach_any(self, "nubus", locators);
	}
}

struct device_driver mainbus_driver = {
    "mainbus",
    mainbus_match,
    mainbus_attach,
    NULL,
    NULL,
    mainbus_scan};
