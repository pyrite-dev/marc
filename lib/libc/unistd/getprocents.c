#include <sys/procinfo.h>
#include <errno.h>
#include <sys/syscall.h>

int getprocents(struct procinfo* buf, int max, int* count) {
	int r;

	r = _syscall(SYS_getprocents, (reg_t)buf, (reg_t)max, (reg_t)count, 0, 0);
	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
