#include <sys/sched.h>

void _sched_save(thread_context_t* dest, thread_context_t* src) {
	*dest = *src;
}

void _sched_restore(thread_context_t* dest, thread_context_t* src) {
	*dest = *src;
}

unsigned int _sched_get_usp(void) {
	register unsigned int value __asm__("a0");

	__asm__ __volatile__("movel %%usp,%%a0" : "=a"(value));

	return value;
}

void _sched_set_usp(unsigned int usp) {
	register unsigned int value __asm__("a0") = usp;

	__asm__ __volatile__("movel %%a0,%%usp" ::"a"(value));
}
