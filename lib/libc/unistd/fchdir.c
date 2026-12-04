#include <errno.h>
#include <unistd.h>

/* TODO: fchdir */

int fchdir(int fd) {
	errno = ENOSYS;
	return -1;
}
