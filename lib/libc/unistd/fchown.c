#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int fchown(int fd, uid_t uid, gid_t gid) {
	int r = _syscall(SYS_fchown, (reg_t)fd, (reg_t)uid, (reg_t)gid, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
