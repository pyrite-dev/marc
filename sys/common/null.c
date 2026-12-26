#include <sys/null.h>
#include <sys/errno.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/device.h>
#include <sys/uio.h>

#include <string.h>

/* this device is kinda special; if it is created as minor 1, it becomes zero */

static int null_open(dev_t dev, int flags, int mode) {
	return 0;
}

static int null_close(dev_t dev, int flags, int mode) {
	return 0;
}

static int null_read(dev_t dev, struct uio* uio, int flags) {
	char   buf[128];
	size_t n;
	int    error;

	if(DEVICE_MINOR(dev) != 1) return 0;

	memset(buf, 0, sizeof(buf));
	while(uio->uio_resid > 0) {
		n     = uio->uio_resid < sizeof(buf) ? uio->uio_resid : sizeof(buf);
		error = uiomove(buf, n, uio);
		if(error != 0) return error;
	}
	return 0;
}

static int null_write(dev_t dev, struct uio* uio, int flags) {
	size_t count;

	count	       = uio->uio_resid;
	uio->uio_resid = 0;
	uio->uio_offset += count;

	return 0;
}

static int null_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	switch(cmd) {
	case DIOCGSIZE:
		*(off_t*)data = 0;
		return 0;
	}

	return ENOTTY;
}

struct cdevsw null_cdevsw = {
    null_open,
    null_close,
    null_read,
    null_write,
    null_ioctl};
