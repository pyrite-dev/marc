#include <stddef.h>
#include <sys/clone.h>
#include <sys/syscall.h>

#include "../../thread/pthread_arch.h"

extern int __pthread_clone(void* stack, struct pthread* p, int* tid);

int __pthread_spawn(void* stack, size_t stack_size, struct pthread* p, int* tid) {
	unsigned char* base;
	int	       r;

	(void)stack_size;
	/* Stack grows up; kernel puts the 64-byte call frame at
	   stack-64, so hand it base+64 and the child grows into
	   the rest of the allocation. */
	base = (unsigned char*)(((unsigned int)stack + 63) & ~63U);
	r    = __pthread_clone(base + 64, p, tid);
	if(r < 0) return -r;
	if(*tid == 0) *tid = r;
	return 0;
}
