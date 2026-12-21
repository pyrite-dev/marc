#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/types.h>

int lchown(const char* path, uid_t uid, gid_t gid) {
	int r = _syscall(SYS_lchown, (reg_t)path, (reg_t)uid, (reg_t)gid, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}
	return r;
}
