#include <sys/times.h>
#include <errno.h>

#include <sys/syscall.h>

clock_t times(struct tms* buf) {
	int err = _syscall(SYS_times, (reg_t)buf, 0, 0, 0, 0);

	if(err < 0) {
		errno = -err;
		return (clock_t)-1;
	}

	return (clock_t)err;
}
