#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

unsigned int alarm(unsigned int seconds) {
	int r = _syscall(SYS_alarm, (reg_t)seconds, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return 0;
	}

	return (unsigned int)r;
}
