#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <sys/clone.h>
#include <sys/futex.h>
#include <sys/time.h>
#include <sys/syscall.h>
#include <time.h>

extern int  __libc_atomic_xchg(volatile int* ptr, int value);
extern int  __libc_atomic_cas(volatile int* ptr, int oldv, int value);
extern int  __libc_atomic_add(volatile int* ptr, int value);
extern int  __libc_atomic_load(volatile int* ptr);
extern void __libc_atomic_store(volatile int* ptr, int value);
extern unsigned int __pthread_get_tp(void);

void* __tls_template;
unsigned int __tls_size;
unsigned int __tls_align;

#define PTHREAD_TCB_SIZE 128

/* The thread control block lives at the thread pointer (%gs:0 points to
   itself).  Thread-local variables occupy negative offsets below it. */
struct pthread {
	pthread_t self;
	int tid;
	void* result;
	volatile int done;
	volatile int detached;
	volatile int joined;
	void* stack;
	size_t stack_size;
	void** keys;
};

static pthread_key_t   pthread_next_key;
static unsigned char   pthread_key_used[PTHREAD_KEYS_MAX];
static void	      (*pthread_key_dtor[PTHREAD_KEYS_MAX])(void*);
static volatile int    pthread_key_lock;

static void lock_word(volatile int* word) {
	if(__libc_atomic_cas(word, 0, 1)) return;

	for(;;) {
		if(__libc_atomic_xchg(word, 2) == 0) return;
		(void)__futex_wait(word, 2, NULL);
	}
}

static void unlock_word(volatile int* word) {
	if(__libc_atomic_xchg(word, 0) == 2) (void)__futex_wake(word, 1);
}

static struct pthread* self_ptr(void) {
	return (struct pthread*)(unsigned int)__pthread_get_tp();
}

pthread_t pthread_self(void) {
	return (pthread_t)__pthread_get_tp();
}

int pthread_equal(pthread_t t1, pthread_t t2) {
	return t1 == t2;
}

static int timespec_expired(const struct timespec* abstime) {
	struct timeval tv;

	if(abstime == NULL) return 0;
	gettimeofday(&tv, NULL);

	if(tv.tv_sec > (time_t)abstime->tv_sec) return 1;
	if(tv.tv_sec == (time_t)abstime->tv_sec && (long)tv.tv_usec * 1000 >= abstime->tv_nsec) return 1;

	return 0;
}

static int timespec_relative(const struct timespec* abstime, struct timespec* rel) {
	struct timeval tv;
	long	       sec;
	long	       nsec;

	if(abstime == NULL) {
		rel->tv_sec  = 0;
		rel->tv_nsec = 0;
		return 1;
	}

	gettimeofday(&tv, NULL);

	sec  = (long)abstime->tv_sec - (long)tv.tv_sec;
	nsec = (long)abstime->tv_nsec - (long)tv.tv_usec * 1000L;

	while(nsec < 0) {
		nsec += 1000000000L;
		sec--;
	}
	while(nsec >= 1000000000L) {
		nsec -= 1000000000L;
		sec++;
	}

	if(sec < 0 || (sec == 0 && nsec <= 0)) return 0;

	rel->tv_sec  = (time_t)sec;
	rel->tv_nsec = nsec;
	return 1;
}

static void run_key_dtors(struct pthread* p) {
	int iter;
	int i;

	for(iter = 0; iter < PTHREAD_DESTRUCTOR_ITERATIONS; iter++) {
		int any = 0;

		for(i = 0; i < PTHREAD_KEYS_MAX; i++) {
			void* value = NULL;
			void (*dtor)(void*) = NULL;

			lock_word(&pthread_key_lock);
			if(pthread_key_used[i] && p->keys != NULL) {
				dtor  = pthread_key_dtor[i];
				value = p->keys[i];
				if(value != NULL) p->keys[i] = NULL;
			}
			unlock_word(&pthread_key_lock);

			if(dtor != NULL && value != NULL) {
				any = 1;
				dtor(value);
			}
		}

		if(!any) break;
	}
}

void pthread_exit(void* retval) {
	struct pthread* self = self_ptr();

	run_key_dtors(self);
	self->result = retval;
	__libc_atomic_store(&self->done, 1);
	(void)__futex_wake(&self->done, 0x7fffffff);

	(void)_syscall(SYS_exit, 0, 0, 0, 0, 0);
	for(;;);
}

void __pthread_entry(void* (*start_routine)(void*), void* arg) {
	void* result = start_routine(arg);

	pthread_exit(result);
	for(;;);
}

int sched_yield(void) {
	struct timespec ts;

	ts.tv_sec  = 0;
	ts.tv_nsec = 1000000L;
	if(nanosleep(&ts, NULL) != 0) return errno;
	return 0;
}

int pthread_create(pthread_t* thread, const pthread_attr_t* attr,
		   void* (*start_routine)(void*), void* arg) {
	struct pthread* p;
	unsigned char* raw;
	unsigned char* stack;
	unsigned int	 tls_tp;
	unsigned int	 tls_size;
	unsigned int	 tls_align;
	unsigned int	 total;
	unsigned long	 top;
	unsigned long	 sp;
	unsigned int*	 frame;
	int		 detachstate = PTHREAD_CREATE_JOINABLE;
	int		 pid = 0;
	int		 r;

	if(thread == NULL || start_routine == NULL) return EINVAL;

	if(attr != NULL) detachstate = attr->detachstate;

	tls_size = __tls_size;
	tls_align = __tls_align;
	if(tls_align < 16) tls_align = 16;

	total = tls_size + tls_align + PTHREAD_TCB_SIZE + 16;
	raw   = malloc(total);
	if(raw == NULL) return ENOMEM;

	if(attr != NULL && attr->stacksize != 0) {
		size_t stack_size = attr->stacksize;
		if(stack_size < PTHREAD_STACK_MIN) stack_size = PTHREAD_STACK_MIN;
		stack = malloc(stack_size);
		if(stack == NULL) {
			free(raw);
			return ENOMEM;
		}
		top = ((unsigned long)stack + stack_size) & ~15UL;
	} else {
		size_t stack_size = 256 * 1024;
		stack = malloc(stack_size);
		if(stack == NULL) {
			free(raw);
			return ENOMEM;
		}
		top = ((unsigned long)stack + stack_size) & ~15UL;
	}

	tls_tp = ((unsigned int)raw + tls_size + tls_align - 1) & ~(tls_align - 1);
	if(tls_size != 0) {
		memset((void*)(tls_tp - tls_size), 0, tls_size);
		if(__tls_template != NULL) memcpy((void*)(tls_tp - tls_size), __tls_template, tls_size);
	}
	memset((void*)tls_tp, 0, PTHREAD_TCB_SIZE);

	p = (struct pthread*)tls_tp;
	p->self	      = (pthread_t)tls_tp;
	p->detached   = detachstate == PTHREAD_CREATE_DETACHED;
	p->stack      = stack;
	p->stack_size = top - (unsigned long)stack;
	p->keys	      = NULL;

	sp    = ((top - 32) & ~15UL) - 8;
	frame = (unsigned int*)sp;

	/* Fake _syscall return frame: pop ebp/edi/esi/ebx, then return
	   directly into __pthread_entry(start_routine, arg). */
	frame[0] = 0;
	frame[1] = 0;
	frame[2] = 0;
	frame[3] = 0;
	frame[4] = (unsigned int)__pthread_entry;
	frame[5] = 0;
	frame[6] = (unsigned int)start_routine;
	frame[7] = (unsigned int)arg;

	r = (int)_syscall(SYS_clone,
			  (reg_t)(CLONE_VM | CLONE_FS | CLONE_FILES | CLONE_SIGHAND | CLONE_THREAD | CLONE_SETTLS | CLONE_PARENT_SETTID),
			  (reg_t)sp,
			  (reg_t)&pid,
			  0,
			  (reg_t)tls_tp);

	if(r < 0) {
		free(stack);
		free(raw);
		return -r;
	}

	p->tid = pid != 0 ? pid : r;
	*thread = (pthread_t)tls_tp;
	return 0;
}

int pthread_join(pthread_t thread, void** retval) {
	struct pthread* p;

	if(thread == 0) return EINVAL;
	if((struct pthread*)(unsigned int)thread == self_ptr()) return EDEADLK;

	p = (struct pthread*)(unsigned int)thread;
	if(__libc_atomic_load(&p->detached)) return EINVAL;
	if(__libc_atomic_xchg(&p->joined, 1)) return EINVAL;

	while(!__libc_atomic_load(&p->done)) {
		int r = __futex_wait(&p->done, 0, NULL);
		if(r == -EINTR) continue;
	}

	if(retval != NULL) *retval = p->result;

	return 0;
}

int pthread_detach(pthread_t thread) {
	struct pthread* p;

	if(thread == 0) return EINVAL;
	p = (struct pthread*)(unsigned int)thread;
	__libc_atomic_store(&p->detached, 1);
	return 0;
}

int pthread_cancel(pthread_t thread) {
	(void)thread;
	return 0;
}

int pthread_kill(pthread_t thread, int sig) {
	(void)thread;
	(void)sig;
	return 0;
}

int pthread_attr_init(pthread_attr_t* attr) {
	if(attr == NULL) return EINVAL;
	attr->detachstate = PTHREAD_CREATE_JOINABLE;
	attr->stacksize	  = 0;
	return 0;
}

int pthread_attr_destroy(pthread_attr_t* attr) {
	(void)attr;
	return 0;
}

int pthread_attr_setdetachstate(pthread_attr_t* attr, int detachstate) {
	if(attr == NULL) return EINVAL;
	if(detachstate != PTHREAD_CREATE_JOINABLE && detachstate != PTHREAD_CREATE_DETACHED) return EINVAL;
	attr->detachstate = detachstate;
	return 0;
}

int pthread_attr_getdetachstate(const pthread_attr_t* attr, int* detachstate) {
	if(attr == NULL || detachstate == NULL) return EINVAL;
	*detachstate = attr->detachstate;
	return 0;
}

int pthread_attr_setstacksize(pthread_attr_t* attr, size_t stacksize) {
	if(attr == NULL || stacksize < PTHREAD_STACK_MIN) return EINVAL;
	attr->stacksize = stacksize;
	return 0;
}

int pthread_attr_getstacksize(const pthread_attr_t* attr, size_t* stacksize) {
	if(attr == NULL || stacksize == NULL) return EINVAL;
	*stacksize = attr->stacksize;
	return 0;
}

int pthread_mutexattr_init(pthread_mutexattr_t* attr) {
	if(attr == NULL) return EINVAL;
	attr->type    = PTHREAD_MUTEX_NORMAL;
	attr->pshared = PTHREAD_PROCESS_PRIVATE;
	return 0;
}

int pthread_mutexattr_destroy(pthread_mutexattr_t* attr) {
	(void)attr;
	return 0;
}

int pthread_mutexattr_settype(pthread_mutexattr_t* attr, int type) {
	if(attr == NULL) return EINVAL;
	attr->type = type;
	return 0;
}

int pthread_mutexattr_gettype(const pthread_mutexattr_t* attr, int* type) {
	if(attr == NULL || type == NULL) return EINVAL;
	*type = attr->type;
	return 0;
}

int pthread_mutexattr_setpshared(pthread_mutexattr_t* attr, int pshared) {
	if(attr == NULL) return EINVAL;
	attr->pshared = pshared;
	return 0;
}

int pthread_mutexattr_getpshared(const pthread_mutexattr_t* attr, int* pshared) {
	if(attr == NULL || pshared == NULL) return EINVAL;
	*pshared = attr->pshared;
	return 0;
}

int pthread_mutex_init(pthread_mutex_t* mutex, const pthread_mutexattr_t* attr) {
	if(mutex == NULL) return EINVAL;
	mutex->lock  = 0;
	mutex->owner = 0;
	mutex->depth = 0;
	mutex->type  = attr != NULL ? attr->type : PTHREAD_MUTEX_NORMAL;
	return 0;
}

int pthread_mutex_destroy(pthread_mutex_t* mutex) {
	if(mutex == NULL) return EINVAL;
	if(__libc_atomic_load(&mutex->lock) != 0) return EBUSY;
	mutex->lock  = 0;
	mutex->owner = 0;
	mutex->depth = 0;
	return 0;
}

static int mutex_lock_common(pthread_mutex_t* mutex, const struct timespec* abstime, int try_only) {
	int self;

	if(mutex == NULL) return EINVAL;

	self = (int)(unsigned int)pthread_self();
	if(mutex->type == PTHREAD_MUTEX_RECURSIVE) {
		if(__libc_atomic_load(&mutex->owner) == self) {
			__libc_atomic_add(&mutex->depth, 1);
			return 0;
		}
	}

	if(__libc_atomic_cas(&mutex->lock, 0, 1)) {
		__libc_atomic_store(&mutex->owner, self);
		__libc_atomic_store(&mutex->depth, 1);
		return 0;
	}

	if(try_only) return EBUSY;

	for(;;) {
		struct timespec rel;
		int		r;

		if(__libc_atomic_cas(&mutex->lock, 0, 1)) break;

		if(mutex->type == PTHREAD_MUTEX_RECURSIVE && __libc_atomic_load(&mutex->owner) == self) {
			__libc_atomic_add(&mutex->depth, 1);
			return 0;
		}

		if(__libc_atomic_xchg(&mutex->lock, 2) == 0) break;

		if(abstime != NULL) {
			if(!timespec_relative(abstime, &rel)) return ETIMEDOUT;
			r = __futex_wait(&mutex->lock, 2, &rel);
		} else {
			r = __futex_wait(&mutex->lock, 2, NULL);
		}

		if(r == -ETIMEDOUT) return ETIMEDOUT;
		if(r == -EINTR || r == -EAGAIN) continue;
		if(r < 0) return -r;
	}

	__libc_atomic_store(&mutex->owner, self);
	__libc_atomic_store(&mutex->depth, 1);
	return 0;
}

int pthread_mutex_lock(pthread_mutex_t* mutex) {
	return mutex_lock_common(mutex, NULL, 0);
}

int pthread_mutex_trylock(pthread_mutex_t* mutex) {
	return mutex_lock_common(mutex, NULL, 1);
}

int pthread_mutex_timedlock(pthread_mutex_t* mutex, const struct timespec* abstime) {
	int r;

	if(mutex == NULL) return EINVAL;
	if(abstime == NULL) return pthread_mutex_lock(mutex);

	r = mutex_lock_common(mutex, abstime, 0);
	return r;
}

int pthread_mutex_unlock(pthread_mutex_t* mutex) {
	if(mutex == NULL) return EINVAL;
	if(mutex->type == PTHREAD_MUTEX_RECURSIVE) {
		if(__libc_atomic_add(&mutex->depth, -1) > 1) return 0;
		__libc_atomic_store(&mutex->depth, 0);
	}

	__libc_atomic_store(&mutex->owner, 0);
	if(__libc_atomic_xchg(&mutex->lock, 0) == 2) (void)__futex_wake(&mutex->lock, 1);
	return 0;
}

int pthread_cond_init(pthread_cond_t* cond, const pthread_condattr_t* attr) {
	(void)attr;
	if(cond == NULL) return EINVAL;
	cond->seq     = 0;
	cond->waiters = 0;
	return 0;
}

int pthread_cond_destroy(pthread_cond_t* cond) {
	(void)cond;
	return 0;
}

int pthread_cond_signal(pthread_cond_t* cond) {
	if(cond == NULL) return EINVAL;
	__libc_atomic_add(&cond->seq, 1);
	if(__libc_atomic_load(&cond->waiters) > 0) (void)__futex_wake(&cond->seq, 1);
	return 0;
}

int pthread_cond_broadcast(pthread_cond_t* cond) {
	if(cond == NULL) return EINVAL;
	__libc_atomic_add(&cond->seq, 1);
	if(__libc_atomic_load(&cond->waiters) > 0) (void)__futex_wake(&cond->seq, 0x7fffffff);
	return 0;
}

static int cond_wait_common(pthread_cond_t* cond, pthread_mutex_t* mutex, const struct timespec* abstime) {
	int seq;
	int timedout = 0;

	if(cond == NULL || mutex == NULL) return EINVAL;

	seq = __libc_atomic_load(&cond->seq);
	__libc_atomic_add(&cond->waiters, 1);
	pthread_mutex_unlock(mutex);

	for(;;) {
		struct timespec rel;
		int		r;

		if(__libc_atomic_load(&cond->seq) != seq) break;

		if(abstime != NULL) {
			if(!timespec_relative(abstime, &rel)) {
				timedout = 1;
				break;
			}
			r = __futex_wait(&cond->seq, seq, &rel);
		} else {
			r = __futex_wait(&cond->seq, seq, NULL);
		}

		if(r == 0) continue;
		if(r == -ETIMEDOUT) {
			if(__libc_atomic_load(&cond->seq) != seq) break;
			timedout = 1;
			break;
		}
		if(r == -EINTR || r == -EAGAIN) continue;
		timedout = 1;
		break;
	}

	__libc_atomic_add(&cond->waiters, -1);
	pthread_mutex_lock(mutex);
	return timedout ? ETIMEDOUT : 0;
}

int pthread_cond_wait(pthread_cond_t* cond, pthread_mutex_t* mutex) {
	return cond_wait_common(cond, mutex, NULL);
}

int pthread_cond_timedwait(pthread_cond_t* cond, pthread_mutex_t* mutex,
			   const struct timespec* abstime) {
	if(abstime == NULL) return pthread_cond_wait(cond, mutex);
	return cond_wait_common(cond, mutex, abstime);
}

int pthread_condattr_init(pthread_condattr_t* attr) {
	if(attr == NULL) return EINVAL;
	attr->clockid = CLOCK_REALTIME;
	return 0;
}

int pthread_condattr_destroy(pthread_condattr_t* attr) {
	(void)attr;
	return 0;
}

int pthread_condattr_setclock(pthread_condattr_t* attr, clockid_t clock_id) {
	if(attr == NULL) return EINVAL;
	attr->clockid = clock_id;
	return 0;
}

int pthread_rwlock_init(pthread_rwlock_t* rwlock, const pthread_rwlockattr_t* attr) {
	(void)attr;
	if(rwlock == NULL) return EINVAL;
	rwlock->lock = 0;
	return 0;
}

int pthread_rwlock_destroy(pthread_rwlock_t* rwlock) {
	if(rwlock == NULL) return EINVAL;
	if(__libc_atomic_load(&rwlock->lock) != 0) return EBUSY;
	return 0;
}

static int rwlock_rdlock_common(pthread_rwlock_t* rwlock, const struct timespec* abstime, int try_only) {
	for(;;) {
		struct timespec rel;
		int		v;
		int		r;

		if(rwlock == NULL) return EINVAL;
		v = __libc_atomic_load(&rwlock->lock);

		if(v >= 0 && v < 0x3fffffff) {
			if(__libc_atomic_cas(&rwlock->lock, v, v + 1)) return 0;
			if(try_only) return EBUSY;
			continue;
		}

		if(try_only) return EBUSY;

		if(abstime != NULL) {
			if(!timespec_relative(abstime, &rel)) return ETIMEDOUT;
			r = __futex_wait(&rwlock->lock, v, &rel);
		} else {
			r = __futex_wait(&rwlock->lock, v, NULL);
		}

		if(r == -ETIMEDOUT) return ETIMEDOUT;
		if(r == -EINTR || r == -EAGAIN) continue;
		if(r < 0) return -r;
	}
}

static int rwlock_wrlock_common(pthread_rwlock_t* rwlock, const struct timespec* abstime, int try_only) {
	for(;;) {
		struct timespec rel;
		int		v;
		int		r;

		if(rwlock == NULL) return EINVAL;
		v = __libc_atomic_load(&rwlock->lock);

		if(v == 0) {
			if(__libc_atomic_cas(&rwlock->lock, 0, -1)) return 0;
			if(try_only) return EBUSY;
			continue;
		}

		if(try_only) return EBUSY;

		if(abstime != NULL) {
			if(!timespec_relative(abstime, &rel)) return ETIMEDOUT;
			r = __futex_wait(&rwlock->lock, v, &rel);
		} else {
			r = __futex_wait(&rwlock->lock, v, NULL);
		}

		if(r == -ETIMEDOUT) return ETIMEDOUT;
		if(r == -EINTR || r == -EAGAIN) continue;
		if(r < 0) return -r;
	}
}

int pthread_rwlock_rdlock(pthread_rwlock_t* rwlock) {
	return rwlock_rdlock_common(rwlock, NULL, 0);
}

int pthread_rwlock_tryrdlock(pthread_rwlock_t* rwlock) {
	return rwlock_rdlock_common(rwlock, NULL, 1);
}

int pthread_rwlock_timedrdlock(pthread_rwlock_t* rwlock, const struct timespec* abstime) {
	if(abstime == NULL) return pthread_rwlock_rdlock(rwlock);
	return rwlock_rdlock_common(rwlock, abstime, 0);
}

int pthread_rwlock_wrlock(pthread_rwlock_t* rwlock) {
	return rwlock_wrlock_common(rwlock, NULL, 0);
}

int pthread_rwlock_trywrlock(pthread_rwlock_t* rwlock) {
	return rwlock_wrlock_common(rwlock, NULL, 1);
}

int pthread_rwlock_timedwrlock(pthread_rwlock_t* rwlock, const struct timespec* abstime) {
	if(abstime == NULL) return pthread_rwlock_wrlock(rwlock);
	return rwlock_wrlock_common(rwlock, abstime, 0);
}

int pthread_rwlock_unlock(pthread_rwlock_t* rwlock) {
	int v;
	int prev;

	if(rwlock == NULL) return EINVAL;
	v = __libc_atomic_load(&rwlock->lock);

	if(v == -1) {
		__libc_atomic_store(&rwlock->lock, 0);
		(void)__futex_wake(&rwlock->lock, 0x7fffffff);
		return 0;
	}

	if(v > 0) {
		prev = __libc_atomic_add(&rwlock->lock, -1);
		if(prev == 1) (void)__futex_wake(&rwlock->lock, 0x7fffffff);
		return 0;
	}

	return EINVAL;
}

int pthread_rwlockattr_init(pthread_rwlockattr_t* attr) {
	if(attr == NULL) return EINVAL;
	attr->pshared = PTHREAD_PROCESS_PRIVATE;
	return 0;
}

int pthread_rwlockattr_destroy(pthread_rwlockattr_t* attr) {
	(void)attr;
	return 0;
}

int pthread_once(pthread_once_t* once_control, void (*init_routine)(void)) {
	volatile int* state;

	if(once_control == NULL || init_routine == NULL) return EINVAL;

	state = (volatile int*)once_control;
	if(__libc_atomic_load(state) == 2) return 0;

	if(__libc_atomic_cas(state, 0, 1)) {
		init_routine();
		__libc_atomic_store(state, 2);
		(void)__futex_wake(state, 0x7fffffff);
		return 0;
	}

	while(__libc_atomic_load(state) != 2) {
		int r = __futex_wait(state, 1, NULL);
		if(r == -EINTR || r == -EAGAIN) continue;
		if(r < 0) return -r;
	}

	return 0;
}

int pthread_key_create(pthread_key_t* key, void (*destructor)(void*)) {
	pthread_key_t i;

	if(key == NULL) return EINVAL;

	lock_word(&pthread_key_lock);
	if(pthread_next_key < 1 || pthread_next_key >= PTHREAD_KEYS_MAX) pthread_next_key = 1;

	for(i = pthread_next_key; i < PTHREAD_KEYS_MAX; i++) {
		if(!pthread_key_used[i]) {
			pthread_next_key = i + 1;
			break;
		}
	}

	if(i >= PTHREAD_KEYS_MAX) {
		pthread_next_key = 1;
		for(i = 1; i < PTHREAD_KEYS_MAX; i++) {
			if(!pthread_key_used[i]) {
				pthread_next_key = i + 1;
				break;
			}
		}
	}

	if(i >= PTHREAD_KEYS_MAX) {
		unlock_word(&pthread_key_lock);
		return EAGAIN;
	}

	pthread_key_used[i] = 1;
	pthread_key_dtor[i] = destructor;
	unlock_word(&pthread_key_lock);

	*key = i;
	return 0;
}

int pthread_key_delete(pthread_key_t key) {
	if(key == 0 || key >= PTHREAD_KEYS_MAX) return EINVAL;

	lock_word(&pthread_key_lock);
	pthread_key_used[key] = 0;
	pthread_key_dtor[key] = NULL;
	unlock_word(&pthread_key_lock);

	return 0;
}

void* pthread_getspecific(pthread_key_t key) {
	struct pthread* p;
	void*		result;

	if(key == 0 || key >= PTHREAD_KEYS_MAX) return NULL;
	p = self_ptr();
	if(p->keys == NULL) return NULL;

	lock_word(&pthread_key_lock);
	result = p->keys[key];
	unlock_word(&pthread_key_lock);

	return result;
}

int pthread_setspecific(pthread_key_t key, const void* value) {
	struct pthread* p;
	int		used;

	if(key == 0 || key >= PTHREAD_KEYS_MAX) return EINVAL;

	p = self_ptr();
	if(p->keys == NULL) {
		void** keys = calloc(PTHREAD_KEYS_MAX, sizeof(void*));
		if(keys == NULL) return ENOMEM;
		p->keys = keys;
	}

	lock_word(&pthread_key_lock);
	used = pthread_key_used[key];
	if(used) p->keys[key] = (void*)value;
	unlock_word(&pthread_key_lock);

	return used ? 0 : EINVAL;
}
