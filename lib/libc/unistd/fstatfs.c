#include <sys/mount.h>
#include <errno.h>

#include <sys/syscall.h>

int fstatfs(int fd, struct statfs* buf) {
	int r = _syscall(SYS_fstatfs, (reg_t)fd, (reg_t)buf, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
