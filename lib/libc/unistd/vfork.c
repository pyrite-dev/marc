#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

pid_t vfork(void) {
	int r = _syscall(SYS_vfork, 0, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
