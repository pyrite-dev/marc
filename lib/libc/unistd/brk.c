#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

int brk(void* addr) {
	int r = _syscall(SYS_brk, (reg_t)addr, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
