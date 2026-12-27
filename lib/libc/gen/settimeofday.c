#include <errno.h>

#include <sys/time.h>
#include <sys/syscall.h>

int settimeofday(const struct timeval* tv, const void* tzp) {
	int r = _syscall(SYS_settimeofday, (reg_t)tv, (reg_t)tzp, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
