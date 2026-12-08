#include <sys/resource.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int getpriority(int which, id_t who) {
	int r = _syscall(SYS_getpriority, which, (reg_t)who, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	/* see sys/common/proc.c why this is needed */
	return r - 20;
}

int setpriority(int which, id_t who, int prio) {
	int r = _syscall(SYS_setpriority, which, (reg_t)who, prio, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
