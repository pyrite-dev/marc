#include <sys/vm86.h>
#include <sys/syscall.h>
#include <errno.h>

int vm86(int intno, struct vm86_regs* regs, void* buffer, size_t buflen) {
	int r = _syscall(SYS_vm86, (reg_t)intno, (reg_t)regs, (reg_t)buffer, (reg_t)buflen, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
