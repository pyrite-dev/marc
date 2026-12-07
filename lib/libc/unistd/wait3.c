#include <sys/wait.h>
#include <sys/resource.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

pid_t wait3(int* status, int options, struct rusage* rusage) {
	int r = _syscall(SYS_wait3, (reg_t)status, options, (reg_t)rusage, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
