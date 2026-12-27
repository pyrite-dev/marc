#include <sys/sched.h>
#include <sys/proc.h>
#include <sys/thread.h>

#include <machine/pmap.h>
#include <machine/thread.h>

void _sched_yield(void) {
	if(sched_started) __asm__ __volatile__("trap #1" ::: "memory");
}

void _sched_idle(void) {
}

void _sched_save(thread_context_t* dest, thread_context_t* src) {
	thread_t* thread = thread_current();

	if(thread != NULL) _thread_fpu_save(thread);
	*dest = *src;
}

void _sched_restore(thread_context_t* dest, thread_context_t* src) {
	thread_t* thread = thread_current();

	if(thread != NULL && thread->proc != NULL)
		pmap_activate(thread->proc->pmap);
	else
		pmap_activate(pmap_kernel());

	*dest = *src;
	if(thread != NULL) _thread_fpu_restore(thread);
}
