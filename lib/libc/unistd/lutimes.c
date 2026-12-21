#include <sys/time.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int lutimes(const char* path, const struct timeval* times) {
	int r = _syscall(SYS_lutimes, (reg_t)path, (reg_t)times, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
