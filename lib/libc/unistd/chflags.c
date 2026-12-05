#include <errno.h>
#include <unistd.h>

int chflags(const char* path, u_long flags) {
	/* TODO */

	errno = ENOSYS;
	return -1;
}
