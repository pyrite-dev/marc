#ifndef __SYS_THREAD_H__
#define __SYS_THREAD_H__

typedef struct thread thread_t;

enum THREAD_STATE {
	THREAD_READY = 0,
	THREAD_RUNNING,
	THREAD_WAITING,
	THREAD_DEAD,
	THREAD_GONE /* dead and switched away for good; safe to free */
};

#include <sys/cdefs.h>
#include <sys/waiter.h>
#include <sys/file.h>
#include <machine/thread.h>
#include <machine/setjmp.h>
#include <machine/regs.h>

#include <stddef.h>

struct proc;

struct thread {
	int state;

	waiter_t* waiting;
	thread_t* wait_prev;
	thread_t* wait_next;

	thread_t* sched_prev;
	thread_t* sched_next;

	void*  stack_base;
	size_t stack_size;

	void (*entry)(void*);
	void* arg;

	unsigned int preempt;
	unsigned int quantum;

	thread_context_t context;

	struct proc* proc;

	void*  kstack_base;
	size_t kstack_size;

	thread_t*     tnext;
	unsigned long twhen;

	/* copyin/copyout fault recovery */
	jmp_buf	     uaccess_jmp;
	int	     uaccess_active;
	unsigned int uaccess_flags;

	/* user thread support */
	struct thread* proc_next;
	unsigned int   tid;
	unsigned int   tls_base;
	unsigned int   futex_addr;
	void*	       clear_child_tid;

	/* FPU/SSE state (16-byte aligned) */
	void* fpu_state;
	void* fpu_state_raw;

	int in_swapq; /* at end: trap.s hardcodes kstack offsets */
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
thread_t* thread_current(void);

int thread_init(thread_t* thread, void* stack, size_t stack_size, void (*entry)(void*), void* arg);

void thread_exit(void);

void thread_start(thread_t* thread);

int _thread_init(thread_t* thread);

int _clone_context(thread_t* thread, struct iregs* iregs, void* stack);

void _tls_activate(unsigned int base);
#endif

__END_EXTERN_C__

#endif
