#include <sys/device.h>

#include "scsi.h"

#include <stdlib.h>
#include <string.h>

struct scsibus_softc {
	struct scsi_transport transport;

	struct device*	       hba;
	struct scsi_transport* adapter;
};

int scsibus_exec(struct device* bus, unsigned int target, unsigned int lun, const unsigned char* cdb, unsigned int cdb_len, unsigned char* data, unsigned int data_len, int data_read) {
	struct scsibus_softc* softc = bus->softc;

	return softc->adapter->exec(softc->hba, target, lun, cdb, cdb_len, data, data_len, data_read);
}

static int scsibus_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int scsibus_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct scsibus_softc* softc;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->transport.exec = scsibus_exec;
	softc->hba	      = parent;
	softc->adapter	      = parent->softc;

	return 0;
}

static int scsibus_occupied(struct device* self, unsigned int target, unsigned int lun) {
	struct device* child = self->first_child;

	while(child != NULL) {
		if(child->locators[DEVICE_LOCATOR_TARGET] == target && child->locators[DEVICE_LOCATOR_LUN] == lun) return 1;

		child = child->next;
	}

	return 0;
}

static void scsibus_scan(struct device* self) {
	unsigned char inquiry[36];
	unsigned int  target;

	/*
	 * Probe LUN 0 only. Some devices answer every LUN even though they have
	 * only one, which would create duplicate disks; multi-LUN devices can
	 * still be configured explicitly.
	 */
	for(target = 0; target < 8; target++) {
		unsigned char cdb[6];
		paddr_t	      locators[DEVICE_LOCATOR_COUNT];
		const char*   name;
		int	      i;

		if(target == 7) continue;

		cdb[0] = SCSI_OP_INQUIRY;
		cdb[1] = 0;
		cdb[2] = 0;
		cdb[3] = 0;
		cdb[4] = sizeof(inquiry);
		cdb[5] = 0;

		if(scsibus_exec(self, target, 0, cdb, sizeof(cdb), inquiry, sizeof(inquiry), 1) != SCSI_STATUS_GOOD) continue;

		switch(inquiry[0] & 0x1f) {
		case 0:
			name = "sd";
			break;
		case 5:
			name = "cd";
			break;
		default:
			continue;
		}

		if(scsibus_occupied(self, target, 0)) continue;

		for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = DEVICE_LOCATOR_UNSET;
		locators[DEVICE_LOCATOR_TARGET] = target;
		locators[DEVICE_LOCATOR_LUN]	= 0;

		device_attach_any(self, name, locators);
	}
}

static void scsibus_detach(struct device* self) {
	struct scsibus_softc* softc = self->softc;

	free(softc);
}

struct device_driver scsibus_driver = {
    "scsibus",
    scsibus_match,
    scsibus_attach,
    NULL,
    scsibus_detach,
    scsibus_scan};
