#ifndef __SYS_WAITER_H__
#define __SYS_WAITER_H__

typedef struct waiter waiter_t;

#include <sys/cdefs.h>
#include <sys/spinlock.h>
#include <sys/thread.h>
#include <sys/interrupt.h>

struct waiter {
	spinlock_t lock;

	thread_t* head;
	thread_t* tail;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void waiter_init(waiter_t* waiter);

void waiter_sleep(waiter_t* waiter, spinlock_t* lock, intr_flags_t flags);
void waiter_unsleep(waiter_t* waiter);
void waiter_unsleep_thread(thread_t* thread);

void waiter_enqueue_locked(waiter_t* waiter, thread_t* thread);
void waiter_dequeue_locked(waiter_t* waiter, thread_t* thread);

void waiter_wakeup(waiter_t* waiter);
void waiter_wakeup_one(waiter_t* waiter);
#endif

__END_EXTERN_C__

#endif
