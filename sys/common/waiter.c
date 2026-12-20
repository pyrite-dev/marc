#include <sys/waiter.h>
#include <sys/cons.h>
#include <sys/panic.h>
#include <sys/spinlock.h>
#include <sys/thread.h>
#include <sys/interrupt.h>
#include <sys/sched.h>

#include <stddef.h>

static void waiter_check(waiter_t* waiter, thread_t* thread) {
	if(thread == NULL) return;
	if(((unsigned long)thread & 3) == 0 && (unsigned long)thread < 0x40000000UL &&
	   thread->waiting == waiter)
		return;
	kprintf("waiter corrupt: waiter 0x%lx head 0x%lx tail 0x%lx thread 0x%lx\r\n",
		(unsigned long)waiter, (unsigned long)waiter->head,
		(unsigned long)waiter->tail, (unsigned long)thread);
	panic("waiter corrupt");
}

void waiter_enqueue_locked(waiter_t* waiter, thread_t* thread) {
	waiter_check(waiter, waiter->tail);
	thread->waiting	  = waiter;
	thread->wait_prev = waiter->tail;
	thread->wait_next = NULL;

	if(waiter->tail == NULL) {
		waiter->head = thread;
	} else {
		waiter->tail->wait_next = thread;
	}

	waiter->tail = thread;
}

void waiter_dequeue_locked(waiter_t* waiter, thread_t* thread) {
	waiter_check(waiter, thread);
	if(thread->wait_prev == NULL) {
		waiter->head = thread->wait_next;
	} else {
		thread->wait_prev->wait_next = thread->wait_next;
	}

	if(thread->wait_next == NULL) {
		waiter->tail = thread->wait_prev;
	} else {
		thread->wait_next->wait_prev = thread->wait_prev;
	}

	thread->waiting	  = NULL;
	thread->wait_prev = NULL;
	thread->wait_next = NULL;
}

void waiter_init(waiter_t* waiter) {
	spinlock_init(&waiter->lock);

	waiter->head = NULL;
	waiter->tail = NULL;
}

void waiter_sleep(waiter_t* waiter, spinlock_t* lock, intr_flags_t flags) {
	thread_t* thread = thread_current();

	{
		intr_flags_t wflags = spinlock_lock_irqsave(&waiter->lock);

		waiter_enqueue_locked(waiter, thread);
		thread->state = THREAD_WAITING;
		spinlock_unlock_irqrestore(&waiter->lock, wflags);
	}

	spinlock_unlock(lock);

	sched_block(flags);

	/* signal wakeup leaves us queued; drop the stale link */
	waiter_unsleep(waiter);

	spinlock_lock_irqsave(lock);
}

/* drop the current thread from a waiter's list after a wakeup that did not come from that waiter */
void waiter_unsleep(waiter_t* waiter) {
	thread_t*    thread = thread_current();
	intr_flags_t flags;

	if(thread == NULL) return;

	if(thread->waiting != waiter) return;

	flags = spinlock_lock_irqsave(&waiter->lock);

	if(thread->waiting == waiter) waiter_dequeue_locked(waiter, thread);

	spinlock_unlock_irqrestore(&waiter->lock, flags);
}

void waiter_unsleep_thread(thread_t* thread) {
	waiter_t*    waiter;
	intr_flags_t flags;

	if(thread == NULL) return;

	waiter = thread->waiting;
	if(waiter == NULL) return;

	flags = spinlock_lock_irqsave(&waiter->lock);
	if(thread->waiting == waiter) waiter_dequeue_locked(waiter, thread);
	spinlock_unlock_irqrestore(&waiter->lock, flags);
}

void waiter_wakeup(waiter_t* waiter) {
	thread_t*    thread;
	intr_flags_t flags = spinlock_lock_irqsave(&waiter->lock);

	while((thread = waiter->head) != NULL) {
		waiter_dequeue_locked(waiter, thread);

		if(thread->state == THREAD_WAITING) sched_wakeup(thread);
	}

	spinlock_unlock_irqrestore(&waiter->lock, flags);
}

void waiter_wakeup_one(waiter_t* waiter) {
	thread_t*    thread;
	intr_flags_t flags = spinlock_lock_irqsave(&waiter->lock);

	thread = waiter->head;

	if(thread != NULL) {
		waiter_dequeue_locked(waiter, thread);

		if(thread->state == THREAD_WAITING) sched_wakeup(thread);
	}

	spinlock_unlock_irqrestore(&waiter->lock, flags);
}
