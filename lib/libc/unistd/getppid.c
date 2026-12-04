#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

pid_t getppid(void) {
	int r = _syscall(SYS_getppid, 0, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
