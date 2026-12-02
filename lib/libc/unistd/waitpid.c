#include <sys/wait.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

pid_t waitpid(pid_t pid, int* status, int options) {
	int r = _syscall(SYS_waitpid, (reg_t)pid, (reg_t)status, options, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
