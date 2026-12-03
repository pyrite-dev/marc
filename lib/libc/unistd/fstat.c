#include <sys/stat.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int fstat(int fd, struct stat* buf) {
	int r = _syscall(SYS_fstat, (reg_t)fd, (reg_t)buf, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
