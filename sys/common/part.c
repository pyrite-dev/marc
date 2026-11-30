#include <sys/part.h>
#include <sys/bootblock.h>
#include <sys/bdev.h>
#include <sys/buf.h>
#include <sys/fcntl.h>
#include <sys/errno.h>
#include <sys/endian.h>

#include <string.h>

static int part_read(struct bdevsw* sw, dev_t dev, unsigned int blkno, void* data) {
	struct buf b;

	memset(&b, 0, sizeof(b));

	b.dev	 = dev;
	b.blkno	 = blkno;
	b.data	 = data;
	b.bcount = 512;
	b.flags	 = BUF_READ;

	sw->strategy(&b);

	return (b.flags & BUF_ERROR) ? -1 : 0;
}

static int part_try_mbr(struct bdevsw* sw, dev_t dev, part_register_t fn, void* cookie) {
	struct mbr_sector sector;
	int		  count = 0;
	int		  i;

	if(part_read(sw, dev, 0, &sector) != 0) return 0;

	if(ltohs(sector.sig) != MBR_SIGNATURE) return 0;

	for(i = 0; i < 4; i++) {
		struct mbr_partition* part = &sector.table[i];

		if(part->type == 0) continue;

		if(fn(cookie, ltohl(part->start_lba), ltohl(part->sectors)) == 0) count++;
	}

	return count;
}

int part_scan(dev_t dev, part_register_t fn, void* cookie) {
	struct bdevsw* sw;
	int	       count;

	if((sw = bdev_lookup(DEVICE_MAJOR(dev))) == NULL) return -1;

	if(sw->open == NULL || sw->open(dev, O_RDONLY, 0) != 0) return -1;

	count = part_try_mbr(sw, dev, fn, cookie);

	if(sw->close != NULL) sw->close(dev, O_RDONLY, 0);

	return count;
}
