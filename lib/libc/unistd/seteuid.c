#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int seteuid(uid_t uid) {
	int r = _syscall(SYS_seteuid, (reg_t)uid, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
