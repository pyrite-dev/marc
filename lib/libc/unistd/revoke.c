#include <errno.h>
#include <unistd.h>

int revoke(const char* path) {
	(void)path;

	errno = ENOSYS;

	return -1;
}
