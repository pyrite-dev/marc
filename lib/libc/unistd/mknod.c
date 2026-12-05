#include <errno.h>
#include <sys/stat.h>

/* TODO: mknod syscall */

int mknod(const char* path, mode_t mode, dev_t dev) {
	errno = ENOSYS;
	return -1;
}
