#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int getgroups(int size, gid_t* list) {
	int r = _syscall(SYS_getgroups, size, (reg_t)list, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
