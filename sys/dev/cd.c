#include <sys/device.h>
#include <sys/cons.h>
#include <sys/cdev.h>
#include <sys/bdev.h>
#include <sys/major.h>
#include <sys/disk.h>
#include <sys/diskdev.h>

#include "scsi.h"

#include <stdlib.h>
#include <string.h>

#define CD_BLOCK_SIZE	   2048
#define CD_UNITS_PER_BLOCK (CD_BLOCK_SIZE / 512)

struct cd_softc {
	struct disk disk;

	struct device*	       bus;
	struct scsi_transport* transport;

	unsigned int target;
	unsigned int lun;

	unsigned char buffer[CD_BLOCK_SIZE];
	unsigned int  cached;
};

static int cd_exec(struct cd_softc* softc, const unsigned char* cdb, unsigned int cdb_len, unsigned char* data, unsigned int data_len, int data_read) {
	return softc->transport->exec(softc->bus, softc->target, softc->lun, cdb, cdb_len, data, data_len, data_read);
}

static int cd_read_block(struct cd_softc* softc, unsigned int block) {
	unsigned char cdb[10];

	if(softc->cached == block) return 0;

	memset(cdb, 0, sizeof(cdb));

	cdb[0] = SCSI_OP_READ10;
	cdb[1] = (softc->lun & 7) << 5;
	cdb[2] = (block >> 24) & 0xff;
	cdb[3] = (block >> 16) & 0xff;
	cdb[4] = (block >> 8) & 0xff;
	cdb[5] = block & 0xff;
	cdb[8] = 1;

	if(cd_exec(softc, cdb, sizeof(cdb), softc->buffer, CD_BLOCK_SIZE, 1) != SCSI_STATUS_GOOD) return -1;

	softc->cached = block;

	return 0;
}

static int cd_transfer(struct disk* disk, unsigned int sector, void* data, int read) {
	struct cd_softc* softc = (struct cd_softc*)disk;
	unsigned int	 block = sector / CD_UNITS_PER_BLOCK;
	unsigned int	 off   = (sector % CD_UNITS_PER_BLOCK) * 512;

	if(!read) return -1;

	if(cd_read_block(softc, block) != 0) return -1;

	memcpy(data, softc->buffer + off, 512);

	return 0;
}

static struct disk_ops cd_disk_ops = {
    cd_transfer};

static char* cd_copy_field(char* dst, const unsigned char* src, int len) {
	char* start = dst;
	int   i;

	for(i = 0; i < len && src[i] != 0; i++) *dst++ = src[i];

	while(dst > start && dst[-1] == ' ') dst--;

	*dst = 0;

	return dst;
}

static int cd_sense(struct cd_softc* softc) {
	unsigned char sense[18];
	unsigned char cdb[6];

	memset(cdb, 0, sizeof(cdb));
	cdb[0] = SCSI_OP_REQUEST_SENSE;
	cdb[1] = (softc->lun & 7) << 5;
	cdb[4] = sizeof(sense);

	if(cd_exec(softc, cdb, sizeof(cdb), sense, sizeof(sense), 1) == SCSI_STATUS_GOOD) {
		kprintf("cd: sense key %x asc %x ascq %x\r\n", sense[2] & 0x0f, sense[12], sense[13]);
		return sense[12];
	}
	return -1;
}

static int cd_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int cd_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct cd_softc* softc;
	unsigned char	 inquiry[36];
	unsigned char	 capacity[8];
	unsigned char	 cdb[10];
	unsigned int	 nblocks;
	unsigned int	 blocksize;
	char*		 p;
	int		 status;
	int		 i;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->bus	 = parent;
	softc->transport = (struct scsi_transport*)parent->softc;
	softc->target	 = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_TARGET], 0);
	softc->lun	 = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_LUN], 0);
	softc->cached	 = (unsigned int)-1;

	memset(cdb, 0, sizeof(cdb));

	cdb[0] = SCSI_OP_INQUIRY;
	cdb[1] = (softc->lun & 7) << 5;
	cdb[4] = sizeof(inquiry);

	status = cd_exec(softc, cdb, 6, inquiry, sizeof(inquiry), 1);
	if(status != SCSI_STATUS_GOOD) {
		free(softc);
		return -1;
	}

	if((inquiry[0] & 0x1f) != 5) {
		free(softc);
		return -1;
	}

	status = SCSI_STATUS_CHECK_CONDITION;
	for(i = 0; i < 10 && status != SCSI_STATUS_GOOD; i++) {
		memset(cdb, 0, sizeof(cdb));

		cdb[0] = SCSI_OP_READ_CAPACITY;
		cdb[1] = (softc->lun & 7) << 5;

		status = cd_exec(softc, cdb, sizeof(cdb), capacity, sizeof(capacity), 1);
		if(status != SCSI_STATUS_GOOD) {
			kprintf("cd: READ CAPACITY status %d (try %d)\r\n", status, i);
			if(cd_sense(softc) == 0x3a) break; /* medium not present */
			memset(cdb, 0, sizeof(cdb));
			cdb[0] = SCSI_OP_TEST_UNIT_READY;
			cdb[1] = (softc->lun & 7) << 5;
			cd_exec(softc, cdb, sizeof(cdb), NULL, 0, 1);
		}
	}
	if(status != SCSI_STATUS_GOOD) {
		free(softc);
		return -1;
	}

	nblocks	  = (((unsigned int)capacity[0] << 24) | ((unsigned int)capacity[1] << 16) | ((unsigned int)capacity[2] << 8) | capacity[3]) + 1;
	blocksize = ((unsigned int)capacity[4] << 24) | ((unsigned int)capacity[5] << 16) | ((unsigned int)capacity[6] << 8) | capacity[7];

	if(nblocks == 0 || blocksize != CD_BLOCK_SIZE) {
		free(softc);
		return -1;
	}

	p    = self->desc;
	*p++ = '<';
	p    = cd_copy_field(p, inquiry + 8, 8);
	if(p[-1] != '<') *p++ = ' ';
	p = cd_copy_field(p, inquiry + 16, 16);
	if(p[-1] == ' ') p--;
	*p++ = '>';
	*p   = 0;

	if(diskdev_init(self, NULL, &cd_disk_ops, nblocks * CD_UNITS_PER_BLOCK, BDEV_MAJOR_CDROM, CDEV_MAJOR_CDROM, 1) == DEVICE_ERROR) {
		free(softc);
		return -1;
	}

	return 0;
}

static void cd_detach(struct device* self) {
	struct cd_softc* softc = self->softc;

	diskdev_detach(&softc->disk);

	free(softc);
}

struct device_driver cd_driver = {
    "cd",
    cd_match,
    cd_attach,
    NULL,
    cd_detach,
    NULL};
