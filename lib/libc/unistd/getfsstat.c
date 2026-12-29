#include <sys/mount.h>
#include <errno.h>

#include <sys/syscall.h>

int getfsstat(struct statfs* buf, long bufsize, int flags) {
	int r = _syscall(SYS_getfsstat, (reg_t)buf, (reg_t)bufsize, (reg_t)flags, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
