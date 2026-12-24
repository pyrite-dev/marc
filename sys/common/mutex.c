#include <sys/mutex.h>
#include <sys/spinlock.h>
#include <sys/waiter.h>
#include <sys/sched.h>
#include <sys/thread.h>
#include <sys/interrupt.h>

void mutex_init(mutex_t* mutex) {
	spinlock_init(&mutex->lock);
	waiter_init(&mutex->waiter);
	mutex->cond = 1;
}

void mutex_lock(mutex_t* mutex) {
	intr_flags_t flags = spinlock_lock_irqsave(&mutex->lock);
	while(!mutex->cond) waiter_sleep(&mutex->waiter, &mutex->lock, flags);
	mutex->cond = 0;
	spinlock_unlock_irqrestore(&mutex->lock, flags);
}

void mutex_unlock(mutex_t* mutex) {
	intr_flags_t flags = spinlock_lock_irqsave(&mutex->lock);
	mutex->cond	   = 1;
	waiter_wakeup_one(&mutex->waiter);
	spinlock_unlock_irqrestore(&mutex->lock, flags);
}

void mutex_wait(mutex_t* mutex, waiter_t* waiter) {
	thread_t*    thread = thread_current();
	intr_flags_t flags  = _intr_save();
	intr_flags_t wflags = spinlock_lock_irqsave(&waiter->lock);

	waiter_enqueue_locked(waiter, thread);
	thread->state = THREAD_WAITING;
	spinlock_unlock_irqrestore(&waiter->lock, wflags);

	mutex_unlock(mutex);
	sched_block(flags);
	waiter_unsleep(waiter);
	mutex_lock(mutex);
}
