#include <errno.h>

#include <sys/time.h>
#include <sys/syscall.h>

int gettimeofday(struct timeval* tv, void* tzp) {
	int r = _syscall(SYS_gettimeofday, (reg_t)tv, (reg_t)tzp, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
