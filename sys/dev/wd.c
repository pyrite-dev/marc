#include <sys/device.h>
#include <sys/bus.h>
#include <sys/cons.h>
#include <sys/interrupt.h>
#include <sys/time.h>
#include <sys/disk.h>
#include <sys/diskdev.h>
#include <sys/major.h>

#include "wd.h"
#include "wdc.h"

#include <stdlib.h>
#include <stddef.h>
#include <string.h>

struct wd_softc {
	struct disk disk;

	struct wdc_softc* wdc;

	int	     drive;
	int	     lba;
	unsigned int heads;
	unsigned int spt;
};

#define WD_MAX_SECTORS 32
#define WD_TIMEOUT_MS  5000

static int wait_drq(bus_space_t* space) {
	unsigned long limit = ticktime(WD_TIMEOUT_MS);
	unsigned long start = ticks;
	unsigned long iter  = 0;
	unsigned char status;

	while(1) {
		if(++iter > 10000000UL) return -1;
		status = bus_space_read8(space, WD_SR);

		if(status & WD_S_BSY) {
			if(ticks - start >= limit) return -1;
			continue;
		}
		if(status & (WD_S_ERR | WD_S_DF)) return -1;
		if(status & WD_S_DRQ) return 0;
		if(ticks - start >= limit) return -1;
	}
}

static int wait_bsy(bus_space_t* space) {
	unsigned long limit = ticktime(WD_TIMEOUT_MS);
	unsigned long start = ticks;
	unsigned long iter  = 0;
	unsigned char status;

	while(1) {
		if(++iter > 10000000UL) return -1;
		status = bus_space_read8(space, WD_SR);

		if(status & (WD_S_ERR | WD_S_DF)) return -1;
		if(!(status & WD_S_BSY)) return 0;
		if(ticks - start >= limit) return -1;
	}
}

static int wd_transfer_many(struct disk* disk, unsigned int sector, void* data_, unsigned int count, int read) {
	struct wd_softc* softc = disk->device->softc;
	unsigned char*	 data  = data_;
	unsigned int	 done  = 0;

	if(count == 0) return 0;

	spinlock_lock(&softc->wdc->lock);

	while(done < count) {
		unsigned int n	 = count - done;
		unsigned int lba = sector + done;
		unsigned int s;

		/* bound the time the controller lock is held */
		if(n > WD_MAX_SECTORS) n = WD_MAX_SECTORS;

		if(wait_bsy(&softc->wdc->space) != 0) goto fail;

		if(softc->lba) {
			bus_space_write8(&softc->wdc->space, WD_DHR, softc->drive | WD_DH_ALWAYS | ((lba >> 24) & 0x0f));
			bus_space_write8(&softc->wdc->space, WD_LBALR, (lba >> 0) & 0xff);
			bus_space_write8(&softc->wdc->space, WD_LBAMR, (lba >> 8) & 0xff);
			bus_space_write8(&softc->wdc->space, WD_LBAHR, (lba >> 16) & 0xff);
		} else {
			unsigned int cyl  = lba / (softc->heads * softc->spt);
			unsigned int head = (lba / softc->spt) % softc->heads;
			unsigned int sec  = lba % softc->spt;

			if(n > softc->spt - sec) n = softc->spt - sec;
			bus_space_write8(&softc->wdc->space, WD_DHR, softc->drive | WD_DH_CHS | head);
			bus_space_write8(&softc->wdc->space, WD_LBALR, sec + 1);
			bus_space_write8(&softc->wdc->space, WD_LBAMR, cyl & 0xff);
			bus_space_write8(&softc->wdc->space, WD_LBAHR, (cyl >> 8) & 0xff);
		}
		bus_space_write8(&softc->wdc->space, WD_SCR, n);

		bus_space_write8(&softc->wdc->space, WD_CR, read ? WD_C_READ : WD_C_WRITE);

		for(s = 0; s < n; s++) {
			if(wait_drq(&softc->wdc->space) != 0) goto fail;

			if(read) {
				bus_space_read_multi16(&softc->wdc->space, WD_DR, data, 512 / 2);
			} else {
				bus_space_write_multi16(&softc->wdc->space, WD_DR, data, 512 / 2);
			}

			data += 512;
		}

		if(wait_bsy(&softc->wdc->space) != 0) goto fail;

		done += n;
	}

	spinlock_unlock(&softc->wdc->lock);

	return 0;

fail:
	spinlock_unlock(&softc->wdc->lock);
	return -1;
}

static int wd_transfer(struct disk* disk, unsigned int sector, void* data, int read) {
	return wd_transfer_many(disk, sector, data, 1, read);
}

static const struct disk_ops wd_disk_ops = {
    wd_transfer,
    wd_transfer_many};

static unsigned int ident_word(unsigned char* buffer, int word) {
	return ((unsigned int)buffer[word * 2] << 8) | buffer[word * 2 + 1];
}

static int wd_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int wd_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct wd_softc* softc;
	unsigned char	 status;
	unsigned char	 buffer[512];
	unsigned int	 nsectors;
	int		 i;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->wdc   = parent->softc;
	softc->drive = args->locators[DEVICE_LOCATOR_DRIVE] ? WD_DH_SLAVE : WD_DH_MASTER;

	spinlock_lock(&softc->wdc->lock);
	bus_space_write8(&softc->wdc->space, WD_DHR, softc->drive | WD_DH_ALWAYS);
	for(i = 0; i < 4; i++) bus_space_read8(&softc->wdc->space, WD_SR); /* 400ns select delay */

	bus_space_write8(&softc->wdc->space, WD_SCR, 0);
	bus_space_write8(&softc->wdc->space, WD_LBALR, 0);
	bus_space_write8(&softc->wdc->space, WD_LBAMR, 0);
	bus_space_write8(&softc->wdc->space, WD_LBAHR, 0);

	bus_space_write8(&softc->wdc->space, WD_CR, WD_C_IDENTIFY);

	status = bus_space_read8(&softc->wdc->space, WD_SR);
	if(status == 0 || status == 0xff) {
		spinlock_unlock(&softc->wdc->lock);
		free(softc);
		return -1;
	}

	if(wait_drq(&softc->wdc->space) != 0) {
		spinlock_unlock(&softc->wdc->lock);
		free(softc);
		return -1;
	}

	for(i = 0; i < 512; i += 2) {
		unsigned short n = bus_space_read16(&softc->wdc->space, WD_DR);

		buffer[i + 0] = (n >> 8) & 0xff;
		buffer[i + 1] = (n >> 0) & 0xff;
	}

	softc->lba = (ident_word(buffer, 49) & (1 << 9)) != 0;
	nsectors   = softc->lba ? (ident_word(buffer, 61) << 16) | ident_word(buffer, 60) : 0;
	if(nsectors == 0 || nsectors > 0x0fffffff) {
		unsigned int cyls;

		if(ident_word(buffer, 53) & 1) {
			cyls	     = ident_word(buffer, 54);
			softc->heads = ident_word(buffer, 55);
			softc->spt   = ident_word(buffer, 56);
		} else {
			cyls	     = ident_word(buffer, 1);
			softc->heads = ident_word(buffer, 3);
			softc->spt   = ident_word(buffer, 6);
		}
		softc->lba = 0;
		nsectors   = cyls * softc->heads * softc->spt;
		if(cyls == 0 || softc->heads == 0 || softc->heads > 16 || softc->spt == 0 || softc->spt > 255 || nsectors == 0) {
			kprintf("wd: IDENTIFY w49=%x w60=%x w61=%x chs=%u/%u/%u, no capacity\r\n", ident_word(buffer, 49), ident_word(buffer, 60), ident_word(buffer, 61), cyls, softc->heads, softc->spt);
			spinlock_unlock(&softc->wdc->lock);
			free(softc);
			return -1;
		}
	}
	spinlock_unlock(&softc->wdc->lock);

	memcpy(self->desc, buffer + 54, 40);
	self->desc[40] = 0;
	for(i = 39; i >= 0; i--) {
		if(self->desc[i] != ' ') break;
		self->desc[i] = 0;
	}

	if(diskdev_init(self, NULL, &wd_disk_ops, nsectors, BDEV_MAJOR_DISK, CDEV_MAJOR_DISK, 0) == DEVICE_ERROR) {
		free(softc);
		return -1;
	}

	return 0;
}

static void wd_detach(struct device* self) {
	struct wd_softc* softc = self->softc;

	diskdev_detach(&softc->disk);

	free(softc);
}

struct device_driver wd_driver = {
    "wd",
    wd_match,
    wd_attach,
    NULL,
    wd_detach,
    NULL};
