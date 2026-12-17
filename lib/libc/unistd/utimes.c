#include <errno.h>
#include <sys/time.h>

#include <sys/syscall.h>
#include <sys/types.h>

int utimes(const char* path, const struct timeval* times) {
	int r = _syscall(SYS_utimes, (reg_t)path, (reg_t)times, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
