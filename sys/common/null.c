#include <sys/null.h>
#include <sys/errno.h>
#include <sys/ioctl.h>
#include <sys/types.h>

static int null_open(dev_t dev, int flags, int mode) {
	return 0;
}

static int null_close(dev_t dev, int flags, int mode) {
	return 0;
}

static int null_read(dev_t dev, struct uio* uio, int flags) {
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
