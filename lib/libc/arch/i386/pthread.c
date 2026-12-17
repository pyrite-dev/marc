#include <errno.h>
#include <stddef.h>
#include <sys/clone.h>
#include <sys/syscall.h>

#include "../../thread/pthread_arch.h"

int __pthread_spawn(void* stack, size_t stack_size, struct pthread* p, int* tid) {
	unsigned long top;
	unsigned long sp;
	unsigned int* frame;
	int	      r;

	top   = ((unsigned long)stack + stack_size) & ~15UL;
	sp    = ((top - 32) & ~15UL) - 8;
	frame = (unsigned int*)sp;

	/* Fake _syscall return frame: pop ebp/edi/esi/ebx, then return
	   directly into __pthread_entry(start, arg). */
	frame[0] = 0;
	frame[1] = 0;
	frame[2] = 0;
	frame[3] = 0;
	frame[4] = (unsigned int)__pthread_entry;
	frame[5] = 0;
	frame[6] = (unsigned int)p->start;
	frame[7] = (unsigned int)p->arg;

	r = (int)_syscall(SYS_clone,
			  (reg_t)(CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD | CLONE_SETTLS | CLONE_PARENT_SETTID),
			  (reg_t)sp,
			  (reg_t)tid,
			  0,
			  (reg_t)p);
	if(r < 0) return -r;
	if(*tid == 0) *tid = r;
	return 0;
}
