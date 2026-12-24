#include <sys/futex.h>
#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/waiter.h>
#include <sys/spinlock.h>
#include <sys/sched.h>
#include <sys/time.h>
#include <sys/uaccess.h>
#include <sys/errno.h>
#include <sys/vm.h>

#include <stddef.h>

#define FUTEX_HASH_SIZE 64

static waiter_t futex_waiters[FUTEX_HASH_SIZE];

static waiter_t* futex_bucket(unsigned int addr) {
	unsigned int h = (addr >> 2) ^ (addr >> 8);

	return &futex_waiters[h & (FUTEX_HASH_SIZE - 1)];
}

static int futex_wake_locked(unsigned int addr, int count) {
	waiter_t* w = futex_bucket(addr);
	thread_t* thread;
	int	  woken = 0;

	if(count <= 0) return 0;

	thread = w->head;
	while(thread != NULL && woken < count) {
		thread_t* next = thread->wait_next;

		if(thread->futex_addr == addr) {
			waiter_dequeue_locked(w, thread);
			if(thread->state == THREAD_WAITING) sched_wakeup(thread);
			woken++;
		}
		thread = next;
	}

	return woken;
}

void futex_wake_user(unsigned int addr, int count) {
	waiter_t*    w = futex_bucket(addr);
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&w->lock);
	(void)futex_wake_locked(addr, count);
	spinlock_unlock_irqrestore(&w->lock, flags);
}

int sys_futex(volatile int* uaddr, int op, int val, const struct timespec* timeout, int* uaddr2, int val3) {
	thread_t*     thread = thread_current();
	int	      cmd;
	int	      allowed;
	int	      cur;
	int	      error;
	int	      have_timeout = 0;
	int	      pinned	   = 0;
	unsigned long deadline	   = 0;
	waiter_t*     w;
	intr_flags_t  flags;

	(void)uaddr2;
	(void)val3;

	if(uaddr == NULL || ((unsigned int)uaddr & 3) != 0) return -EINVAL;
	if(thread == NULL) return -ESRCH;

	allowed = FUTEX_CMD_MASK | FUTEX_PRIVATE_FLAG | FUTEX_CLOCK_REALTIME;
	if((op & ~allowed) != 0) return -EINVAL;
	cmd = op & FUTEX_CMD_MASK;

	if(cmd == FUTEX_WAKE) {
		int woken;

		w     = futex_bucket((unsigned int)uaddr);
		flags = spinlock_lock_irqsave(&w->lock);
		woken = futex_wake_locked((unsigned int)uaddr, val);
		spinlock_unlock_irqrestore(&w->lock, flags);
		return woken;
	}
	if(cmd != FUTEX_WAIT) return -ENOSYS;

	error = copyin(&cur, (const void*)uaddr, sizeof(cur));
	if(error) return -error;
	if(cur != val) return -EAGAIN;

	if(timeout != NULL) {
		struct timespec	   ts;
		unsigned long long ms;

		error = copyin(&ts, timeout, sizeof(ts));
		if(error) return -error;
		if(ts.tv_sec < 0 || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L) return -EINVAL;

		if(ts.tv_sec == 0 && ts.tv_nsec == 0) return -ETIMEDOUT;

		ms = (unsigned long long)ts.tv_sec * 1000ULL + ((unsigned long long)ts.tv_nsec + 999999ULL) / 1000000ULL;
		if(ms > 0xffffffffULL) ms = 0xffffffffULL;

		deadline     = ticks + ticktime((unsigned int)ms);
		have_timeout = 1;
	}

	pinned = vm_pin_range(proc_current(), (const void*)uaddr, sizeof(cur), 0) == 0;

	w     = futex_bucket((unsigned int)uaddr);
	flags = spinlock_lock_irqsave(&w->lock);

	error = copyin(&cur, (const void*)uaddr, sizeof(cur));
	if(error || cur != val || (have_timeout && (long)(ticks - deadline) >= 0)) {
		spinlock_unlock_irqrestore(&w->lock, flags);
		if(pinned) vm_unpin_range(proc_current(), (const void*)uaddr, sizeof(cur));
		if(error) return -error;
		return cur != val ? -EAGAIN : -ETIMEDOUT;
	}

	if(have_timeout) sched_timeout_arm(deadline);

	waiter_enqueue_locked(w, thread);
	thread->futex_addr = (unsigned int)uaddr;
	thread->state	   = THREAD_WAITING;

	spinlock_unlock(&w->lock);
	if(pinned) vm_unpin_range(proc_current(), (const void*)uaddr, sizeof(cur));
	sched_block(flags);

	{
		int timedout = 0;

		flags = spinlock_lock_irqsave(&w->lock);
		if(thread->waiting == w) {
			waiter_dequeue_locked(w, thread);
			if(have_timeout) timedout = 1;
		}
		spinlock_unlock_irqrestore(&w->lock, flags);
		if(have_timeout) sched_timeout_disarm();

		return timedout ? -ETIMEDOUT : 0;
	}
}
