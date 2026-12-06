#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int setgroups(int size, const gid_t* list) {
	int r = _syscall(SYS_setgroups, size, (reg_t)list, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
