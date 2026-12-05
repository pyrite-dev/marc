#include <errno.h>
#include <sys/stat.h>

/* TODO: mknod syscall */

int mkfifo(const char* path, mode_t mode) {
	errno = ENOSYS;
	return -1;
}
