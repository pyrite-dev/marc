#include <sys/thread.h>

#include <stdlib.h>
#include <string.h>

#define KERNEL_STACK_SIZE 4096

extern void _thread_user_exit(void);

int _thread_init(thread_t* thread) {
	unsigned int base;
	unsigned int top;
	unsigned int sp;
	unsigned int kstack;
	unsigned int ktop;

	if(thread == NULL || thread->stack_base == NULL) {
		return -1;
	}

	base = (unsigned int)thread->stack_base;
	top  = (base + thread->stack_size) & ~3U;

	if(top < base || top - base < 22) {
		return -1;
	}

	kstack = (unsigned int)malloc(KERNEL_STACK_SIZE);
	if(kstack == 0) return -1;

	ktop = (kstack + KERNEL_STACK_SIZE) & ~3U;

	sp = top - 8;

	((unsigned int*)sp)[0] = (unsigned int)_thread_user_exit; /* return address */
	((unsigned int*)sp)[1] = (unsigned int)thread->arg;	  /* argument */

	memset(&thread->context, 0, sizeof(thread->context));

	thread->context.usp = sp;
	thread->context.sp  = ktop;
	thread->context.sr  = 0x0000; /* user mode, interrupt priority mask 0 */
	thread->context.pc  = (unsigned int)thread->entry;

	return 0;
}
