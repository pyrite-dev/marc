#include <sys/bus.h>

#include <stdlib.h>

void bus_space_init(bus_space_t* space, paddr_t locators[DEVICE_LOCATOR_COUNT]) {
	paddr_t addr   = locators[DEVICE_LOCATOR_ADDR];
	paddr_t waddr  = locators[DEVICE_LOCATOR_WADDR];
	paddr_t stride = locators[DEVICE_LOCATOR_STRIDE];

	space->port   = locators[DEVICE_LOCATOR_PORT];
	space->addr   = addr;
	space->waddr  = waddr;
	space->stride = stride;

	if(stride == DEVICE_LOCATOR_UNSET) {
		space->rbase = addr;
		space->wbase = waddr == DEVICE_LOCATOR_UNSET ? addr : waddr;
		space->rem   = 0;
	} else {
		paddr_t mask = stride - 1;

		if((stride & mask) == 0) {
			space->rbase = addr & ~mask;
			space->rem   = addr & mask;
		} else {
			space->rbase = addr - addr % stride;
			space->rem   = addr % stride;
		}

		space->wbase = waddr == DEVICE_LOCATOR_UNSET ? space->rbase : waddr;
	}
}
