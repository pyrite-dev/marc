#include <sys/wait.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

pid_t wait(int* status) {
	int r = _syscall(SYS_wait, (reg_t)status, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
