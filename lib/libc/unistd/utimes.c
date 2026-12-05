#include <errno.h>
#include <sys/time.h>

/* TODO: utimes syscall */

int utimes(const char* path, const struct timeval* times) {
	errno = ENOSYS;
	return -1;
}
