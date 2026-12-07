#include <sys/proc.h>
#include <sys/thread.h>

#include <machine/regs.h>

#include <stdlib.h>
#include <string.h>

#define KERNEL_STACK_SIZE 8192

extern void _thread_kernel_exit(void);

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

	if(top < base || top - base < 8) {
		return -1;
	}

	kstack = (unsigned int)malloc(KERNEL_STACK_SIZE);
	if(kstack == 0) return -1;

	ktop = (kstack + KERNEL_STACK_SIZE) & ~3U;

	sp = top - 8;

	((unsigned int*)sp)[0] = (unsigned int)_thread_kernel_exit; /* return address */
	((unsigned int*)sp)[1] = (unsigned int)thread;		    /* thread_start's argument */

	memset(&thread->context, 0, sizeof(thread->context));

	thread->context.usp    = sp;
	thread->context.esp    = sp;
	thread->context.ktop   = ktop;
	thread->context.eip    = (unsigned int)thread_start;
	thread->context.cs     = I386_SEG_KCODE;
	thread->context.ss     = I386_SEG_KDATA;
	thread->context.ds     = I386_SEG_KDATA;
	thread->context.es     = I386_SEG_KDATA;
	thread->context.eflags = 0x202; /* interrupts enabled */

	thread->kstack_base = (void*)kstack;
	thread->kstack_size = KERNEL_STACK_SIZE;

	return 0;
}

void _vfork_context(thread_context_t* ctx, struct iregs* iregs, unsigned int retval) {
	*ctx	   = *iregs;
	ctx->eax   = retval;

	ctx->esp   = ctx->usp;
}

void _vfork_save(vfork_context_t* ctx, struct iregs* iregs) {
	volatile unsigned int* sp = (volatile unsigned int*)iregs->usp;
	unsigned int	       i;

	for(i = 0; i < VFORK_SAVE_WORDS; i++) ctx->sp[i] = sp[i];
}

void _vfork_restore(vfork_context_t* ctx, thread_context_t* thread_ctx) {
	volatile unsigned int* sp = (volatile unsigned int*)thread_ctx->usp;
	unsigned int	       i;

	for(i = 0; i < VFORK_SAVE_WORDS; i++) sp[i] = ctx->sp[i];
}
