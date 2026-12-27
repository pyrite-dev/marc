#include <sys/sched.h>
#include <sys/thread.h>
#include <sys/interrupt.h>
#include <sys/proc.h>
#include <sys/time.h>
#include <sys/waiter.h>
#include <sys/swap.h>
#include <sys/uaccess.h>
#include <sys/errno.h>

#include <stdlib.h>
#include <string.h>

static char idle_stack[8192];

static thread_t*    current_thread;
static thread_t*    ready_head;
static thread_t*    ready_tail;
static thread_t*    idle_thread;
static unsigned int resched_pending;

static void idle_entry(void* arg) {
	(void)arg;
	for(;;) {
		if(ready_head != NULL) {
			resched_pending = 1;
			_sched_yield();
		} else {
			_sched_idle();
		}
	}
}

static char swap_stack[8192];

static thread_t* swap_thread;
static thread_t* swap_head;
static thread_t* swap_tail;

static void swap_entry(void* arg);

int sched_started = 0;

static unsigned long last_tick;

thread_t* thread_current(void) {
	return current_thread;
}

int thread_init(thread_t* thread, void* stack, size_t stack_size, void (*entry)(void*), void* arg) {
	thread->state = THREAD_WAITING;

	thread->waiting	  = NULL;
	thread->wait_prev = NULL;
	thread->wait_next = NULL;

	thread->sched_prev = NULL;
	thread->sched_next = NULL;
	thread->in_swapq   = 0;

	thread->tnext = NULL;
	thread->twhen = 0;

	thread->uaccess_active = 0;

	thread->stack_base = stack;
	thread->stack_size = stack_size;

	thread->proc = NULL;

	thread->entry = entry;
	thread->arg   = arg;

	thread->preempt = 0;
	thread->quantum = SCHED_QUANTUM;

	thread->fpu_state     = NULL;
	thread->fpu_state_raw = NULL;

	memset(&thread->context, 0, sizeof(thread->context));

	if(_thread_init(thread) != 0) return -1;

	return 0;
}

void thread_exit(void) {
	thread_t*    thread = current_thread;
	intr_flags_t flags;

	flags = _intr_save();

	thread->state = THREAD_DEAD;

	sched_block(flags);

	while(1);
}

void thread_start(thread_t* thread) {
	thread->entry(thread->arg);

	sys_exit(0);

	while(1);
}

static void ready_insert(thread_t* thread) {
	thread->sched_prev = ready_tail;
	thread->sched_next = NULL;

	if(ready_tail == NULL) {
		ready_head = thread;
	} else {
		ready_tail->sched_next = thread;
	}

	ready_tail = thread;
}

static void ready_remove(thread_t* thread) {
	if(thread->sched_prev == NULL) {
		ready_head = thread->sched_next;
	} else {
		thread->sched_prev->sched_next = thread->sched_next;
	}

	if(thread->sched_next == NULL) {
		ready_tail = thread->sched_prev;
	} else {
		thread->sched_next->sched_prev = thread->sched_prev;
	}

	thread->sched_prev = NULL;
	thread->sched_next = NULL;
}

static int thread_needs_swap(thread_t* thread) {
	proc_t* need = thread->proc;

	if(need == NULL) return 0;
	if(need->vfork && need->parent != NULL && need->parent->group != NULL) need = need->parent;
	if(need->group == NULL) return 0;
	return !(need->group->resident == need && need->swap_state == SWAP_RESIDENT);
}

static thread_t* ready_get(void) {
	thread_t* thread;

	for(thread = ready_head; thread != NULL; thread = thread->sched_next) {
		if(!thread_needs_swap(thread)) break;
	}
	if(thread == NULL) thread = ready_head;
	if(thread != NULL) ready_remove(thread);

	return thread;
}

void sched_init(void) {
	current_thread = NULL;
	ready_head     = NULL;
	ready_tail     = NULL;

	idle_thread = malloc(sizeof(*idle_thread));
	thread_init(idle_thread, idle_stack, sizeof(idle_stack), idle_entry, NULL);

	resched_pending = 0;
	sched_started	= 0;

	idle_thread->state	= THREAD_READY;
	idle_thread->quantum	= SCHED_QUANTUM;
	idle_thread->preempt	= 0;
	idle_thread->sched_prev = NULL;
	idle_thread->sched_next = NULL;

	swap_thread = malloc(sizeof(*swap_thread));
	thread_init(swap_thread, swap_stack, sizeof(swap_stack), swap_entry, NULL);
	swap_head = NULL;
	swap_tail = NULL;
}

void sched_start(void) {
	intr_flags_t flags = _intr_save();

	sched_started = 1;

	_intr_restore(flags);

	while(1);
}

void sched_add(thread_t* thread) {
	intr_flags_t flags;

	flags = _intr_save();

	if(thread->in_swapq || thread->state == THREAD_DEAD || thread->state == THREAD_GONE || thread->state == THREAD_READY || thread->state == THREAD_RUNNING) {
		_intr_restore(flags);
		return;
	}

	thread->state	= THREAD_READY;
	thread->quantum = SCHED_QUANTUM;

	thread->sched_prev = NULL;
	thread->sched_next = NULL;

	ready_insert(thread);

	_intr_restore(flags);
}

void sched_remove(thread_t* thread) {
	intr_flags_t flags;

	flags = _intr_save();

	if(thread->state == THREAD_READY) {
		ready_remove(thread);
		thread->state = THREAD_WAITING;
	}

	_intr_restore(flags);
}

static void ready_insert_head(thread_t* thread) {
	thread->sched_prev = NULL;
	thread->sched_next = ready_head;

	if(ready_head == NULL) {
		ready_tail = thread;
	} else {
		ready_head->sched_prev = thread;
	}

	ready_head = thread;
}

static void swap_enqueue(thread_t* thread) {
	thread->in_swapq   = 1;
	thread->state	   = THREAD_WAITING;
	thread->sched_prev = swap_tail;
	thread->sched_next = NULL;

	if(swap_tail == NULL) {
		swap_head = thread;
	} else {
		swap_tail->sched_next = thread;
	}
	swap_tail = thread;
}

static void swap_remove(thread_t* thread) {
	thread_t* cur;

	for(cur = swap_head; cur != NULL; cur = cur->sched_next) {
		if(cur != thread) continue;

		if(thread->sched_prev == NULL) {
			swap_head = thread->sched_next;
		} else {
			thread->sched_prev->sched_next = thread->sched_next;
		}
		if(thread->sched_next == NULL) {
			swap_tail = thread->sched_prev;
		} else {
			thread->sched_next->sched_prev = thread->sched_prev;
		}
		thread->sched_prev = NULL;
		thread->sched_next = NULL;
		thread->in_swapq   = 0;
		return;
	}
}

void sched_swap_wakeup(void) {
	if(swap_thread != NULL && swap_thread->state == THREAD_WAITING) sched_wakeup(swap_thread);
}

static void swap_entry(void* arg) {
	intr_flags_t flags;
	proc_t*	     need;
	thread_t*    target;
	int	     service;
	int	     fail_sleep = 10;

	for(;;) {
		while(swap_head == NULL) {
			service = proc_swap_service();
			if(service > 0) continue;
			if(swap_enabled() || service < 0) {
				sched_sleep_until(ticks + (service < 0 ? 10 : 50));
				continue;
			}
			flags = _intr_save();
			if(swap_head != NULL) {
				_intr_restore(flags);
				continue;
			}
			swap_thread->state = THREAD_WAITING;
			sched_block(flags);
		}

		flags  = _intr_save();
		target = swap_head;
		swap_remove(target);
		_intr_restore(flags);

		if(target->state == THREAD_DEAD || target->state == THREAD_GONE) continue;

		need = target->proc;

		if(need != NULL && need->vfork && need->parent != NULL && need->parent->group != NULL) need = need->parent;

		if(need != NULL) {
			int error;

			proc_swap_ref(need);
			error = proc_swap_to(need);
			if(error != 0) {
				proc_swap_unref(need);
				proc_swap_pressure();
				flags = _intr_save();
				swap_enqueue(target);
				_intr_restore(flags);
				sched_sleep_until(ticks + fail_sleep);
				if(fail_sleep < 200) fail_sleep *= 2;
				continue;
			}
			fail_sleep = 10;
		}

		flags = _intr_save();

		if(target->state == THREAD_WAITING) {
			target->state	= THREAD_READY;
			target->quantum = SCHED_QUANTUM;

			target->sched_prev = NULL;
			target->sched_next = NULL;

			ready_insert_head(target);
		}

		_intr_restore(flags);
		if(need != NULL) proc_swap_unref(need);
	}
}

static proc_t* sched_need(thread_t* thread) {
	proc_t* need;

	need = thread->proc;

	if(need == NULL) return NULL;

	if(need->vfork && need->parent != NULL && need->parent->group != NULL) need = need->parent;

	return need;
}

static thread_t* sched_divert(thread_t* old, thread_t* next) {
	proc_t* need;

	need = sched_need(next);

	if(need == NULL) return next;
	if(need->group == NULL) return next;
	if(need->group->resident == need && need->swap_state == SWAP_RESIDENT) return next;

	swap_enqueue(next);

	if(old == swap_thread) return NULL;
	if(swap_thread->state == THREAD_READY) ready_remove(swap_thread);

	return swap_thread;
}

static thread_t* sched_choose(void) {
	thread_t* next;

	next = ready_get();

	if(next == NULL) next = idle_thread;

	return next;
}

static thread_t* timeout_head;

static void timeout_remove(thread_t* thread) {
	thread_t** link;

	for(link = &timeout_head; *link != NULL; link = &(*link)->tnext) {
		if(*link == thread) {
			*link	      = thread->tnext;
			thread->tnext = NULL;
			return;
		}
	}
}

static void timeout_check(void) {
	thread_t** link;

	link = &timeout_head;

	while(*link != NULL) {
		thread_t* thread = *link;

		if((long)(ticks - thread->twhen) >= 0) {
			*link	      = thread->tnext;
			thread->tnext = NULL;

			if(thread->state == THREAD_WAITING) sched_wakeup(thread);
		} else {
			link = &thread->tnext;
		}
	}
}

void sched_kill_thread(thread_t* thread) {
	intr_flags_t flags;

	if(thread == NULL) return;

	flags = _intr_save();

	if(thread->state == THREAD_READY) ready_remove(thread);
	swap_remove(thread);
	if(thread->waiting != NULL) waiter_unsleep_thread(thread);
	timeout_remove(thread);

	/* removed from every queue and not running: never resumes */
	thread->state = THREAD_GONE;

	_intr_restore(flags);
}

void sched_timeout_arm(unsigned long deadline) {
	thread_t*    thread = current_thread;
	intr_flags_t flags;

	if(thread == NULL) return;

	flags = _intr_save();

	thread->twhen = deadline;
	thread->tnext = timeout_head;
	timeout_head  = thread;

	_intr_restore(flags);
}

void sched_timeout_disarm(void) {
	thread_t*    thread = current_thread;
	intr_flags_t flags;

	if(thread == NULL) return;

	flags = _intr_save();
	timeout_remove(thread);
	_intr_restore(flags);
}

void sched_sleep_until(unsigned long deadline) {
	thread_t*    thread = current_thread;
	intr_flags_t flags;

	if(thread == NULL) return;

	flags = _intr_save();

	thread->twhen = deadline;
	thread->tnext = timeout_head;
	timeout_head  = thread;

	thread->state = THREAD_WAITING;

	sched_block(flags);

	flags = _intr_save();
	timeout_remove(thread);
	_intr_restore(flags);
}

#define FSHIFT	11
#define FIXED_1 (1 << FSHIFT)

static long	  avenrun[3];
static const long cexp[3] = {2014, 2041, 2046}; /* exp(-1/60), exp(-1/300), exp(-1/900) */

static void loadavg_sample(void) {
	thread_t* thread;
	long	  n;
	int	  i;

	n = 0;
	if(current_thread != NULL && current_thread->proc != NULL) n++;
	for(thread = ready_head; thread != NULL; thread = thread->sched_next) {
		if(thread->proc != NULL) n++;
	}
	for(thread = swap_head; thread != NULL; thread = thread->sched_next) {
		if(thread->proc != NULL) n++;
	}

	for(i = 0; i < 3; i++) {
		avenrun[i] = (avenrun[i] * cexp[i] + n * FIXED_1 * (FIXED_1 - cexp[i])) >> FSHIFT;
	}
}

int sys_getloadavg(long* buf) {
	long avg[3];
	int  error;
	int  i;

	if(buf == NULL) return -EFAULT;

	for(i = 0; i < 3; i++) avg[i] = avenrun[i];

	error = copyout(buf, avg, sizeof(avg));
	if(error != 0) return -error;

	return 3;
}

void sched_tick(void) {
	thread_t* thread;

	ticks++;

	if(hz > 0 && ticks % (unsigned long)hz == 0) loadavg_sample();

	timeout_check();
	proc_alarm_check();

	thread = current_thread;

	if(thread == NULL) return;

	if(thread == idle_thread) {
		if(ready_head != NULL) resched_pending = 1;
		return;
	}

	if(thread->quantum > 0) thread->quantum--;

	if(thread->quantum == 0) resched_pending = 1;
}

void sched_preempt(thread_context_t* context) {
	thread_t* old;
	thread_t* next;

	old = current_thread;

	if(old == NULL) {
		next = sched_choose();

		next = sched_divert(NULL, next);

		next->state   = THREAD_RUNNING;
		next->quantum = SCHED_QUANTUM;
		if(next->proc != NULL) next->proc->swap_last_run = ticks;

		current_thread	= next;
		resched_pending = 0;
		last_tick	= ticks;

		_sched_restore(context, &next->context);
		return;
	}

	if(old->preempt != 0) return;

	if(!resched_pending) return;

	_sched_save(&old->context, context);

	if(old->state == THREAD_RUNNING) {
		old->state   = THREAD_READY;
		old->quantum = SCHED_QUANTUM;

		if(old != idle_thread) ready_insert(old);
	}

	next = sched_choose();

	if(next == old) {
		old->state	= THREAD_RUNNING;
		old->quantum	= SCHED_QUANTUM;
		resched_pending = 0;
		return;
	}

	next = sched_divert(old, next);

	if(next == NULL) {
		old->state	= THREAD_RUNNING;
		old->quantum	= SCHED_QUANTUM;
		resched_pending = 0;
		return;
	}

	if(old->state == THREAD_DEAD) {
		proc_t* parent = old->proc != NULL ? old->proc->parent : NULL;

		old->state = THREAD_GONE;
		if(parent != NULL) waiter_wakeup(&parent->childwait);
	}

	if(old->proc != NULL) old->proc->uticks += ticks - last_tick;
	last_tick = ticks;

	next->state   = THREAD_RUNNING;
	next->quantum = SCHED_QUANTUM;
	if(next->proc != NULL) next->proc->swap_last_run = ticks;
	current_thread	= next;
	resched_pending = 0;

	_sched_restore(context, &next->context);
}

void sched_block(intr_flags_t flags) {
	thread_t* thread = current_thread;

	resched_pending = 1;

	_intr_restore(flags);

	_sched_yield();
	while(thread->state != THREAD_RUNNING) __BARRIER__();
}

void sched_wakeup(thread_t* thread) {
	intr_flags_t flags;

	flags = _intr_save();

	if(thread->state == THREAD_WAITING && !thread->in_swapq) {
		thread->state	= THREAD_READY;
		thread->quantum = SCHED_QUANTUM;

		thread->sched_prev = NULL;
		thread->sched_next = NULL;

		ready_insert(thread);
		resched_pending = 1;
	}

	_intr_restore(flags);
}

unsigned long sched_proc_ticks(proc_t* proc) {
	unsigned long total = proc->uticks;

	if(current_thread != NULL && current_thread->proc == proc) total += ticks - last_tick;

	return total;
}

void sched_preempt_disable(void) {
	thread_t* thread;

	thread = current_thread;

	if(thread != NULL) thread->preempt++;
}

void sched_preempt_enable(void) {
	thread_t* thread;

	thread = current_thread;

	if(thread == NULL) return;

	if(thread->preempt > 0) thread->preempt--;
}
