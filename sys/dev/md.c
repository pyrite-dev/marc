#include <sys/device.h>
#include <sys/cdev.h>
#include <sys/bdev.h>
#include <sys/major.h>
#include <sys/disk.h>
#include <sys/diskdev.h>
#include <sys/initrd.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct md_softc {
	struct disk disk;

	unsigned char* base;
	unsigned int   nsectors;
};

static int md_transfer_many(struct disk* disk, unsigned int sector, void* data, unsigned int count, int read) {
	struct md_softc* softc = (struct md_softc*)disk;
	size_t		 bytes;

	if(count == 0) return 0;
	if(sector >= softc->nsectors || count > softc->nsectors - sector) return -1;

	bytes = (size_t)count * 512;

	if(read) {
		memcpy(data, softc->base + sector * 512, bytes);
	} else {
		memcpy(softc->base + sector * 512, data, bytes);
	}

	return 0;
}

static int md_transfer(struct disk* disk, unsigned int sector, void* data, int read) {
	return md_transfer_many(disk, sector, data, 1, read);
}

static struct disk_ops md_disk_ops = {
    md_transfer,
    md_transfer_many};

static int md_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int md_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct md_softc* softc;
	unsigned int	 size;

	if(initrd_start == NULL || initrd_end == NULL) return -1;

	size = (unsigned int)((char*)initrd_end - (char*)initrd_start);
	if(size < 512) return -1;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->base	= (unsigned char*)initrd_start;
	softc->nsectors = size / 512;

	snprintf(self->desc, sizeof(self->desc), "<%u KB>", size / 1024);

	if(diskdev_init(self, NULL, &md_disk_ops, softc->nsectors, BDEV_MAJOR_MD, CDEV_MAJOR_MD, 0) == DEVICE_ERROR) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	return 0;
}

static void md_detach(struct device* self) {
	struct md_softc* softc = self->softc;

	diskdev_detach(&softc->disk);

	free(softc);
}

struct device_driver md_driver = {
    "md",
    md_match,
    md_attach,
    NULL,
    md_detach,
    NULL};
