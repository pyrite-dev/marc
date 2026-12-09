#ifndef __SYS_DISK_H__
#define __SYS_DISK_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/device.h>
#include <sys/mutex.h>
#include <sys/buf.h>

struct disk;

struct disk_ops {
	int (*transfer)(struct disk* disk, unsigned int sector, void* data, int read);
	int (*transfer_many)(struct disk* disk, unsigned int sector, void* data, unsigned int count, int read);
};

struct disk {
	struct device* device;
	dev_t	       dev;
	dev_t	       rdev;

	int bdev_major;
	int cdev_major;
	int readonly;

	const struct disk_ops* ops;

	struct disk* parent;
	unsigned int start;
	struct disk* partitions;
	struct disk* next;

	unsigned int nsectors;
	mutex_t	     lock;

	unsigned char bounce[512];
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void disk_init(struct disk* disk, const struct disk_ops* ops);

int  disk_open(struct disk* disk, int flags, int mode);
int  disk_close(struct disk* disk, int flags, int mode);
void disk_strategy(struct disk* disk, struct buf* buf);
int  disk_ioctl(struct disk* disk, unsigned long cmd, void* data, int flags);
#endif

__END_EXTERN_C__

#endif
