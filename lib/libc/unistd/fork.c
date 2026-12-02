#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

pid_t fork(void) {
	int r = _syscall(SYS_fork, 0, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
