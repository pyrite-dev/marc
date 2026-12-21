#include <sys/stat.h>
#include <sys/time.h>
#include <sys/syscall.h>
#include <errno.h>

int futimens(int fd, const struct timespec times[2]) {
	int r = _syscall(SYS_futimens, (reg_t)fd, (reg_t)times, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}
	return 0;
}
