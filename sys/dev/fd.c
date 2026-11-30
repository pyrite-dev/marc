#include <sys/device.h>
#include <sys/disk.h>
#include <sys/diskdev.h>
#include <sys/major.h>

#include "fd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct fd_softc {
	struct disk disk;

	struct device*		   controller;
	const struct fd_transport* transport;
	unsigned int		   drive;

	unsigned int nsectors;
};

static int fd_transfer(struct disk* disk, unsigned int sector, void* data, int read) {
	struct fd_softc* softc = disk->device->softc;

	if(sector >= softc->nsectors) return -1;

	if(read) {
		if(softc->transport->read == NULL) return -1;

		return softc->transport->read(softc->controller, softc->drive, sector, data);
	}

	if(softc->transport->write == NULL) return -1;

	return softc->transport->write(softc->controller, softc->drive, sector, data);
}

static const struct disk_ops fd_disk_ops = {
    fd_transfer};

static int fd_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int fd_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct fd_softc*     softc;
	struct fd_transport* transport = parent->softc;
	struct fd_geometry   geometry;
	unsigned int	     drive;
	char		     name[8];

	if(transport == NULL || transport->probe == NULL) return -1;

	drive = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_DRIVE], self->unit);

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->controller = parent;
	softc->transport  = transport;
	softc->drive	  = drive;

	if(transport->probe(parent, drive, &geometry) != 0) goto fail;
	if(geometry.sectors == 0) goto fail;

	softc->nsectors = geometry.sectors;

	snprintf(name, sizeof(name), "fd%u", self->unit);

	if(diskdev_init(self, name, &fd_disk_ops, softc->nsectors, BDEV_MAJOR_DISK, CDEV_MAJOR_DISK, transport->write == NULL) == DEVICE_ERROR) goto fail;

	strcpy(self->desc, "<Floppy>");

	return 0;

fail:
	if(transport->motor != NULL) transport->motor(parent, drive, 0);

	free(softc);
	self->softc = NULL;
	return -1;
}

static void fd_detach(struct device* self) {
	struct fd_softc* softc = self->softc;

	if(softc == NULL) return;

	diskdev_detach(&softc->disk);

	if(softc->transport->motor != NULL) softc->transport->motor(softc->controller, softc->drive, 0);

	free(softc);
	self->softc = NULL;
}

struct device_driver fd_driver = {
    "fd",
    fd_match,
    fd_attach,
    NULL,
    fd_detach,
    NULL};
