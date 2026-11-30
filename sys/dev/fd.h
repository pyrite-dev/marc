#ifndef __FD_H__
#define __FD_H__

#include <sys/device.h>

struct fd_geometry {
	unsigned int sectors;
};

struct fd_transport {
	int (*probe)(struct device* controller, unsigned int drive, struct fd_geometry* geometry);
	int (*read)(struct device* controller, unsigned int drive, unsigned int sector, void* data);
	int (*write)(struct device* controller, unsigned int drive, unsigned int sector, const void* data);
	void (*motor)(struct device* controller, unsigned int drive, int on);
};

#endif
