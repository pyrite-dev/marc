#ifndef __PTHREAD_ARCH_H__
#define __PTHREAD_ARCH_H__

#include <pthread.h>
#include <stddef.h>

/* do not change where start/arg are located */
struct pthread {
	pthread_t    self;
	int	     tid;
	void*	     result;
	volatile int done;
	volatile int detached;
	volatile int joined;
	void*	     stack;
	size_t	     stack_size;
	void**	     keys;
	void* (*start)(void*);
	void* arg;
};

void* __pthread_get_tp(void);
int   __pthread_spawn(void* stack, size_t stack_size, struct pthread* p, int* tid);
void  __pthread_entry(void* (*start_routine)(void*), void* arg);

#endif
