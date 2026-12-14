#include <sys/vm86.h>
#include <sys/syscall.h>
#include <errno.h>

int vm86(unsigned long cmd, struct vm86_struct* info) {
	int r = (int)_syscall(SYS_vm86, (reg_t)cmd, (reg_t)info, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
