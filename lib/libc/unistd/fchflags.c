#include <errno.h>
#include <unistd.h>

/* TODO: chflags syscall (no writer for st_flags anywhere in the tree) */

int fchflags(int fd, u_long flags) {
	(void)fd;
	(void)flags;

	errno = ENOSYS;
	return -1;
}
