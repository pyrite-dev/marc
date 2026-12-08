#include <sys/resource.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int getrusage(int who, struct rusage* rusage) {
	int r = _syscall(SYS_getrusage, who, (reg_t)rusage, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
