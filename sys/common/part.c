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

static int part_try_apm(struct bdevsw* sw, dev_t dev, part_register_t fn, void* cookie) {
	struct apm_driver_desc ddr;
	struct apm_partition   part;
	unsigned char	       block[512];
	unsigned int	       block_size;
	unsigned int	       units;
	unsigned int	       map_count;
	unsigned int	       slot;
	int		       count = 0;

	if(part_read(sw, dev, 0, block) != 0) return -1;

	memcpy(&ddr, block, sizeof(ddr));
	if(btohs(ddr.signature) != APM_DRIVER_MAGIC) return -1;

	block_size = btohs(ddr.block_size);
	if(block_size < 512 || (block_size % 512) != 0) return -1;

	units = block_size / 512;

	if(part_read(sw, dev, units, block) != 0) return -1;

	memcpy(&part, block, sizeof(part));
	if(btohs(part.signature) != APM_PARTITION_MAGIC) return -1;

	map_count = btohl(part.map_count);
	if(map_count == 0 || map_count > 64) return -1;

	for(slot = 1; slot <= map_count; slot++) {
		unsigned long long pos	  = (unsigned long long)slot * block_size;
		unsigned int	   sector = (unsigned int)(pos / 512);
		unsigned long long start;
		unsigned long long length;

		if(part_read(sw, dev, sector, block) != 0) break;

		memcpy(&part, block, sizeof(part));
		if(btohs(part.signature) != APM_PARTITION_MAGIC) break;

		start  = (unsigned long long)btohl(part.start_block) * units;
		length = (unsigned long long)btohl(part.block_count) * units;

		if(length == 0) continue;
		if(start > 0xffffffffULL || length > 0xffffffffULL) continue;

		if(fn(cookie, (unsigned int)start, (unsigned int)length, 0) == 0) count++;
	}

	return count;
}

static int part_is_extended(unsigned int type) {
	return type == 0x05 || type == 0x0f || type == 0x85;
}

static int part_try_ebr(struct bdevsw* sw, dev_t dev, part_register_t fn, void* cookie, unsigned int base, unsigned int size) {
	struct mbr_sector sector;
	unsigned int	  ebr	= base;
	int		  count = 0;
	int		  guard;

	for(guard = 0; guard < 64; guard++) {
		struct mbr_partition* part;
		struct mbr_partition* next;
		unsigned int	      start;

		if(ebr < base || ebr - base >= size) break;
		if(part_read(sw, dev, ebr, &sector) != 0) break;
		if(ltohs(sector.sig) != MBR_SIGNATURE) break;

		part = &sector.table[0];
		if(part->type != 0 && !part_is_extended(part->type) && ltohl(part->sectors) != 0) {
			start = ebr + ltohl(part->start_lba);
			if(start >= ebr && fn(cookie, start, ltohl(part->sectors), part->type) == 0) count++;
		}

		next = &sector.table[1];
		if(!part_is_extended(next->type) || ltohl(next->sectors) == 0) break;
		if(base + ltohl(next->start_lba) <= ebr) break;
		ebr = base + ltohl(next->start_lba);
	}

	return count;
}

static int part_try_mbr(struct bdevsw* sw, dev_t dev, part_register_t fn, void* cookie) {
	struct mbr_sector sector;
	int		  count = 0;
	int		  i;

	if(part_read(sw, dev, 0, &sector) != 0) return -1;

	if(ltohs(sector.sig) != MBR_SIGNATURE) return -1;

	for(i = 0; i < 4; i++) {
		struct mbr_partition* part = &sector.table[i];

		if(part->type == 0) continue;

		if(part_is_extended(part->type)) {
			count += part_try_ebr(sw, dev, fn, cookie, ltohl(part->start_lba), ltohl(part->sectors));
			continue;
		}

		if(fn(cookie, ltohl(part->start_lba), ltohl(part->sectors), part->type) == 0) count++;
	}

	return count;
}

int part_scan(dev_t dev, part_register_t fn, void* cookie) {
	struct bdevsw* sw;
	int	       count;

	if((sw = bdev_lookup(DEVICE_MAJOR(dev))) == NULL) return -1;

	if(sw->open == NULL || sw->open(dev, O_RDONLY, 0) != 0) return -1;

	count = part_try_mbr(sw, dev, fn, cookie);
	if(count < 0) count = part_try_apm(sw, dev, fn, cookie);

	if(sw->close != NULL) sw->close(dev, O_RDONLY, 0);

	return count;
}
