#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

void* sbrk(long incr) {
	char* cur;
	int   r;

	r = _syscall(SYS_brk, 0, 0, 0, 0, 0);
	if(r < 0) {
		errno = -r;
		return (void*)-1;
	}

	cur = (char*)r;
	if(incr == 0) return cur;

	r = _syscall(SYS_brk, (reg_t)(cur + incr), 0, 0, 0, 0);
	if(r < 0) {
		errno = -r;
		return (void*)-1;
	}
	if((char*)r != cur + incr) {
		errno = ENOMEM;
		return (void*)-1;
	}

	return cur;
}
