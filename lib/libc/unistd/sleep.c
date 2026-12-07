#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

unsigned int sleep(unsigned int seconds) {
	int r = _syscall(SYS_sleep, (reg_t)seconds, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return seconds;
	}

	return (unsigned int)r;
}
