#include <errno.h>
#include <sys/stat.h>
#include <sys/syscall.h>

int mknod(const char* path, mode_t mode, dev_t dev) {
	int r;

	r = _syscall(SYS_mknod, (reg_t)path, (reg_t)mode, (reg_t)dev, 0, 0);
	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
