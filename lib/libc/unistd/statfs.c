#include <sys/mount.h>
#include <errno.h>

#include <sys/syscall.h>

int statfs(const char* path, struct statfs* buf) {
	int r = _syscall(SYS_statfs, (reg_t)path, (reg_t)buf, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
