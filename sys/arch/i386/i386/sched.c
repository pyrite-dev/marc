#include <sys/sched.h>
#include <sys/thread.h>
#include <sys/proc.h>

#include <machine/pmap.h>
#include <machine/interrupt.h>

void _sched_yield(void) {
	__asm__ __volatile__("int $0x81" ::: "memory");
}

void _sched_idle(void) {
	__asm__ __volatile__("sti; hlt" ::: "memory");
}

void _sched_save(thread_context_t* dest, thread_context_t* src) {
	thread_t* thread = thread_current();

	if(thread != NULL) _thread_fpu_save(thread);

	*dest = *src;
}

void _sched_restore(thread_context_t* dest, thread_context_t* src) {
	thread_t* thread = thread_current();

	if(thread != NULL && thread->proc != NULL) {
		pmap_activate(thread->proc->pmap);
	} else {
		pmap_activate(pmap_kernel());
	}

	if(thread != NULL)
		i386_tls_activate(thread->tls_base);
	else
		i386_tls_activate(0);

	if(thread != NULL) _thread_fpu_restore(thread);

	*dest = *src;
}
