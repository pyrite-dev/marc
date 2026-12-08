#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

pid_t setsid(void) {
	int r = _syscall(SYS_setsid, 0, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return (pid_t)r;
}
