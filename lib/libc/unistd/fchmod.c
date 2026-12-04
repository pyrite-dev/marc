#include <sys/stat.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int fchmod(int fd, mode_t mode) {
	int r = _syscall(SYS_fchmod, (reg_t)fd, (reg_t)mode, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
