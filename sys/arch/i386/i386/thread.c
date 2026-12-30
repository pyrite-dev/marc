#include <sys/proc.h>
#include <sys/thread.h>

#include <machine/cpu.h>
#include <machine/regs.h>

#include <stdlib.h>
#include <string.h>

#define KERNEL_STACK_SIZE 8192

extern void _thread_kernel_exit(void);

#define FPU_STATE_SIZE 512

static void fpu_save(void* state) {
	unsigned int features = i386_cpu_features();

	if(features & I386_CPU_FXSR) {
		__asm__ __volatile__("fxsave (%0)" ::"r"(state) : "memory");
	} else if(features & I386_CPU_FPU) {
		__asm__ __volatile__("fsave (%0)" ::"r"(state) : "memory");
		__asm__ __volatile__("frstor (%0)" ::"r"(state) : "memory");
	}
}

static void fpu_restore(const void* state) {
	unsigned int features = i386_cpu_features();

	if(features & I386_CPU_FXSR) {
		__asm__ __volatile__("fxrstor (%0)" ::"r"(state) : "memory");
	} else if(features & I386_CPU_FPU) {
		__asm__ __volatile__("frstor (%0)" ::"r"(state) : "memory");
	}
}

static void fpu_set_default(void* state) {
	unsigned char* p = state;

	memset(p, 0, FPU_STATE_SIZE);
	*(unsigned short*)(p + 0) = 0x037f; /* x87 control word */
	if(i386_cpu_features() & I386_CPU_FXSR) {
		*(unsigned int*)(p + 24) = 0x1f80; /* MXCSR */
		*(unsigned int*)(p + 28) = 0xffff; /* MXCSR mask */
	} else {
		/* fsave layout */
		*(unsigned short*)(p + 8) = 0xffff;
	}
}

int _thread_fpu_alloc(thread_t* thread) {
	unsigned char* raw;
	unsigned int   aligned;

	if(thread == NULL) return -1;
	if(thread->fpu_state != NULL) return 0;

	raw = malloc(FPU_STATE_SIZE + 16);
	if(raw == NULL) return -1;

	aligned		      = ((unsigned int)raw + 15U) & ~15U;
	thread->fpu_state_raw = raw;
	thread->fpu_state     = (void*)aligned;
	fpu_set_default(thread->fpu_state);
	return 0;
}

int _thread_fpu_inherit(thread_t* dst, thread_t* src) {
	if(_thread_fpu_alloc(dst) != 0) return -1;

	if(src == thread_current()) {
		fpu_save(dst->fpu_state);
	} else if(src != NULL && src->fpu_state != NULL) {
		memcpy(dst->fpu_state, src->fpu_state, FPU_STATE_SIZE);
	} else {
		fpu_set_default(dst->fpu_state);
	}
	return 0;
}

void _thread_fpu_reset(thread_t* thread) {
	if(thread == NULL) return;
	if(_thread_fpu_alloc(thread) != 0) return;
	fpu_set_default(thread->fpu_state);
}

void _thread_fpu_free(thread_t* thread) {
	if(thread == NULL) return;
	if(thread->fpu_state_raw != NULL) free(thread->fpu_state_raw);
	thread->fpu_state_raw = NULL;
	thread->fpu_state     = NULL;
}

void _thread_fpu_save(thread_t* thread) {
	if(thread != NULL && thread->fpu_state != NULL) fpu_save(thread->fpu_state);
}

void _thread_fpu_restore(thread_t* thread) {
	if(thread != NULL && thread->fpu_state != NULL) fpu_restore(thread->fpu_state);
}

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
	thread->context.fs     = I386_SEG_UDATA;
	thread->context.gs     = 0x33;	/* TLS selector */
	thread->context.eflags = 0x202; /* interrupts enabled */

	thread->kstack_base = (void*)kstack;
	thread->kstack_size = KERNEL_STACK_SIZE;

	if(_thread_fpu_alloc(thread) != 0) return -1;

	return 0;
}

void _vfork_context(thread_context_t* ctx, struct iregs* iregs, unsigned int retval) {
	*ctx	 = *iregs;
	ctx->eax = retval;

	ctx->esp = ctx->usp;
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

int _clone_context(thread_t* thread, struct iregs* iregs, void* stack) {
	thread->context	     = *iregs;
	thread->context.eip  = iregs->eip;
	thread->context.eax  = 0;
	thread->context.esp  = (reg_t)stack;
	thread->context.usp  = (reg_t)stack;
	thread->context.ktop = 0;
	if(thread->context.cs == 0) thread->context.cs = I386_SEG_UCODE;
	if(thread->context.ss == 0) thread->context.ss = I386_SEG_UDATA;
	if(thread->context.ds == 0) thread->context.ds = I386_SEG_UDATA;
	if(thread->context.es == 0) thread->context.es = I386_SEG_UDATA;
	if(thread->context.fs == 0) thread->context.fs = I386_SEG_UDATA;
	if(thread->context.gs == 0) thread->context.gs = 0x33;
	return 0;
}

void _tls_activate(unsigned int base) {
	extern void i386_tls_activate(unsigned int base);
	i386_tls_activate(base);
}
