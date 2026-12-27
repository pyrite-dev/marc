#include <sys/proc.h>
#include <sys/thread.h>

#include <machine/cpu.h>
#include <machine/regs.h>
#include <machine/pmap.h>

#include <stdlib.h>
#include <string.h>

#define KERNEL_STACK_SIZE 16384
#define VFORK_STACK_WORDS (sizeof(((vfork_context_t*)0)->sp) / sizeof(((vfork_context_t*)0)->sp[0]))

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

	if(pmap_mmu_present()) {
		/*
		 * With an MMU the kernel has to run privileged, user mode is
		 * limited to the pages of the current user address space.
		 */
		sp = ktop - 8;

		((unsigned int*)sp)[0] = (unsigned int)_thread_user_exit; /* return address */
		((unsigned int*)sp)[1] = (unsigned int)thread->arg;	  /* argument */

		memset(&thread->context, 0, sizeof(thread->context));

		thread->context.usp = sp;
		thread->context.sp  = sp;
		thread->context.sr  = 0x2000; /* supervisor, interrupt priority mask 0 */
	} else {
		sp = top - 8;

		((unsigned int*)sp)[0] = (unsigned int)_thread_user_exit; /* return address */
		((unsigned int*)sp)[1] = (unsigned int)thread->arg;	  /* argument */

		memset(&thread->context, 0, sizeof(thread->context));

		thread->context.usp = sp;
		thread->context.sp  = ktop;
		thread->context.sr  = 0x0000; /* user mode, interrupt priority mask 0 */
	}

	thread->context.pc  = (unsigned int)thread->entry;
	thread->kstack_base = (void*)kstack;
	thread->kstack_size = KERNEL_STACK_SIZE;

	if(_thread_fpu_alloc(thread) != 0) {
		free((void*)kstack);
		thread->kstack_base = NULL;
		thread->kstack_size = 0;
		return -1;
	}

	return 0;
}

void _vfork_context(thread_context_t* ctx, struct iregs* iregs, unsigned int retval) {
	*ctx	  = *iregs;
	ctx->d[0] = retval;
}

void _vfork_save(vfork_context_t* ctx, struct iregs* iregs) {
	volatile unsigned int* sp = (volatile unsigned int*)iregs->usp;
	unsigned int	       i;

	for(i = 0; i < VFORK_STACK_WORDS; i++) ctx->sp[i] = sp[i];
}

void _vfork_restore(vfork_context_t* ctx, thread_context_t* thread_ctx) {
	unsigned int i;

	for(i = 0; i < 4; i++) thread_ctx->d[2 + i] = ctx->sp[i];
	thread_ctx->usp += VFORK_STACK_WORDS * sizeof(ctx->sp[0]);
	thread_ctx->pc = ctx->sp[VFORK_STACK_WORDS - 1];
}

static int m68k_fpu_enabled(void) {
	return m68k_cpu >= M68K_CPU_68020;
}

int _thread_fpu_alloc(thread_t* thread) {
	struct m68k_fpu_state* st;

	if(thread == NULL) return -1;
	thread->fpu_state     = NULL;
	thread->fpu_state_raw = NULL;
	if(!m68k_fpu_enabled()) return 0;

	st = (struct m68k_fpu_state*)malloc(sizeof(*st));
	if(st == NULL) return -1;
	memset(st, 0, sizeof(*st));
	thread->fpu_state     = st;
	thread->fpu_state_raw = st;
	return 0;
}

int _thread_fpu_inherit(thread_t* dst, thread_t* src) {
	if(dst == NULL) return -1;
	if(dst->fpu_state == NULL) {
		if(_thread_fpu_alloc(dst) != 0) return -1;
	}
	if(src != NULL && src->fpu_state != NULL) {
		memcpy(dst->fpu_state, src->fpu_state, sizeof(struct m68k_fpu_state));
	} else {
		memset(dst->fpu_state, 0, sizeof(struct m68k_fpu_state));
	}
	return 0;
}

void _thread_fpu_reset(thread_t* thread) {
	if(thread == NULL || thread->fpu_state == NULL) return;
	memset(thread->fpu_state, 0, sizeof(struct m68k_fpu_state));
}

void _thread_fpu_free(thread_t* thread) {
	if(thread == NULL) return;
	if(thread->fpu_state_raw != NULL) {
		free(thread->fpu_state_raw);
	}
	thread->fpu_state     = NULL;
	thread->fpu_state_raw = NULL;
}

void _thread_fpu_save(thread_t* thread) {
	struct m68k_fpu_state* st;

	if(thread == NULL || !m68k_fpu_enabled()) return;
	st = (struct m68k_fpu_state*)thread->fpu_state;
	if(st == NULL) return;
	__asm__ __volatile__(
	    "fmovem.l %%fpcr/%%fpsr/%%fpiar,%0\n\t"
	    "fmovem.x %%fp0-%%fp7,%1\n\t"
	    : "=m"(st->control), "=m"(st->regs));
}

void _thread_fpu_restore(thread_t* thread) {
	struct m68k_fpu_state* st;

	if(thread == NULL || !m68k_fpu_enabled()) return;
	st = (struct m68k_fpu_state*)thread->fpu_state;
	if(st == NULL) return;
	__asm__ __volatile__(
	    "fmovem.l %0,%%fpcr/%%fpsr/%%fpiar\n\t"
	    "fmovem.x %1,%%fp0-%%fp7\n\t"
	    :
	    : "m"(st->control), "m"(st->regs));
}

int _clone_context(thread_t* thread, struct iregs* iregs, void* stack) {
	thread->context	     = *iregs;
	thread->context.d[0] = 0;
	thread->context.usp  = (unsigned int)stack;
	thread->context.sp   = ((unsigned int)thread->kstack_base + thread->kstack_size) & ~3U;
	return 0;
}

void _tls_activate(unsigned int base) {
	(void)base;
}
