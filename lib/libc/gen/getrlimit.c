#include <sys/resource.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int getrlimit(int resource, struct rlimit* rlp) {
	int r = _syscall(SYS_getrlimit, resource, (reg_t)rlp, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}

int setrlimit(int resource, const struct rlimit* rlp) {
	int r = _syscall(SYS_setrlimit, resource, (reg_t)rlp, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
