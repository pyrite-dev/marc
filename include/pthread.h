#ifndef __PTHREAD_H__
#define __PTHREAD_H__

#include <sys/cdefs.h>
#include <stddef.h>
#include <sched.h>
#include <time.h>

typedef unsigned long pthread_t;
typedef unsigned int  pthread_key_t;
typedef int	      pthread_once_t;

#define PTHREAD_ONCE_INIT 0

#define PTHREAD_KEYS_MAX	      64
#define PTHREAD_DESTRUCTOR_ITERATIONS 4
#define PTHREAD_STACK_MIN	      16384

#define PTHREAD_CREATE_JOINABLE	  0
#define PTHREAD_CREATE_DETACHED	  1
#define PTHREAD_CREATE_UNDETACHED PTHREAD_CREATE_JOINABLE

#define PTHREAD_MUTEX_NORMAL	    0
#define PTHREAD_MUTEX_RECURSIVE	    1
#define PTHREAD_MUTEX_ERRORCHECK    2
#define PTHREAD_MUTEX_DEFAULT	    PTHREAD_MUTEX_NORMAL
#define PTHREAD_MUTEX_RECURSIVE_NP  PTHREAD_MUTEX_RECURSIVE
#define PTHREAD_MUTEX_TIMED_NP	    PTHREAD_MUTEX_NORMAL
#define PTHREAD_MUTEX_ADAPTIVE_NP   PTHREAD_MUTEX_NORMAL
#define PTHREAD_MUTEX_ERRORCHECK_NP PTHREAD_MUTEX_ERRORCHECK

#define PTHREAD_PROCESS_PRIVATE 0
#define PTHREAD_PROCESS_SHARED	1

#define PTHREAD_CANCEL_ENABLE	    0
#define PTHREAD_CANCEL_DISABLE	    1
#define PTHREAD_CANCEL_DEFERRED	    0
#define PTHREAD_CANCEL_ASYNCHRONOUS 1
#define PTHREAD_CANCELED	    ((void*)-1)

typedef struct {
	volatile int lock;
	volatile int owner;
	volatile int depth;
	int	     type;
} pthread_mutex_t;

typedef struct {
	int type;
	int pshared;
} pthread_mutexattr_t;

typedef struct {
	volatile int seq;
	volatile int waiters;
} pthread_cond_t;

typedef struct {
	int clockid;
} pthread_condattr_t;

typedef struct {
	volatile int lock;
} pthread_rwlock_t;

typedef struct {
	int pshared;
} pthread_rwlockattr_t;

typedef struct {
	int    detachstate;
	size_t stacksize;
} pthread_attr_t;

#define PTHREAD_MUTEX_INITIALIZER		{0, 0, 0, PTHREAD_MUTEX_NORMAL}
#define PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP	{0, 0, 0, PTHREAD_MUTEX_RECURSIVE}
#define PTHREAD_ERRORCHECK_MUTEX_INITIALIZER_NP {0, 0, 0, PTHREAD_MUTEX_ERRORCHECK}
#define PTHREAD_COND_INITIALIZER		{0, 0}
#define PTHREAD_RWLOCK_INITIALIZER		{0}

__BEGIN_EXTERN_C__

int	  pthread_create(pthread_t* thread, const pthread_attr_t* attr,
			 void* (*start_routine)(void*), void*	  arg);
int	  pthread_join(pthread_t thread, void** retval);
int	  pthread_detach(pthread_t thread);
void	  pthread_exit(void* retval);
pthread_t pthread_self(void);
int	  pthread_equal(pthread_t t1, pthread_t t2);
int	  pthread_cancel(pthread_t thread);
int	  pthread_kill(pthread_t thread, int sig);
int	  pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void));

int pthread_attr_init(pthread_attr_t* attr);
int pthread_attr_destroy(pthread_attr_t* attr);
int pthread_attr_setdetachstate(pthread_attr_t* attr, int detachstate);
int pthread_attr_getdetachstate(const pthread_attr_t* attr, int* detachstate);
int pthread_attr_setstacksize(pthread_attr_t* attr, size_t stacksize);
int pthread_attr_getstacksize(const pthread_attr_t* attr, size_t* stacksize);

int pthread_mutex_init(pthread_mutex_t* mutex, const pthread_mutexattr_t* attr);
int pthread_mutex_destroy(pthread_mutex_t* mutex);
int pthread_mutex_lock(pthread_mutex_t* mutex);
int pthread_mutex_trylock(pthread_mutex_t* mutex);
int pthread_mutex_timedlock(pthread_mutex_t* mutex, const struct timespec* abstime);
int pthread_mutex_unlock(pthread_mutex_t* mutex);

int pthread_mutexattr_init(pthread_mutexattr_t* attr);
int pthread_mutexattr_destroy(pthread_mutexattr_t* attr);
int pthread_mutexattr_settype(pthread_mutexattr_t* attr, int type);
int pthread_mutexattr_gettype(const pthread_mutexattr_t* attr, int* type);
int pthread_mutexattr_setpshared(pthread_mutexattr_t* attr, int pshared);
int pthread_mutexattr_getpshared(const pthread_mutexattr_t* attr, int* pshared);

int pthread_cond_init(pthread_cond_t* cond, const pthread_condattr_t* attr);
int pthread_cond_destroy(pthread_cond_t* cond);
int pthread_cond_signal(pthread_cond_t* cond);
int pthread_cond_broadcast(pthread_cond_t* cond);
int pthread_cond_wait(pthread_cond_t* cond, pthread_mutex_t* mutex);
int pthread_cond_timedwait(pthread_cond_t* cond, pthread_mutex_t* mutex,
			   const struct timespec* abstime);
int pthread_condattr_init(pthread_condattr_t* attr);
int pthread_condattr_destroy(pthread_condattr_t* attr);
int pthread_condattr_setclock(pthread_condattr_t* attr, clockid_t clock_id);

int pthread_rwlock_init(pthread_rwlock_t* rwlock, const pthread_rwlockattr_t* attr);
int pthread_rwlock_destroy(pthread_rwlock_t* rwlock);
int pthread_rwlock_rdlock(pthread_rwlock_t* rwlock);
int pthread_rwlock_tryrdlock(pthread_rwlock_t* rwlock);
int pthread_rwlock_timedrdlock(pthread_rwlock_t* rwlock, const struct timespec* abstime);
int pthread_rwlock_wrlock(pthread_rwlock_t* rwlock);
int pthread_rwlock_trywrlock(pthread_rwlock_t* rwlock);
int pthread_rwlock_timedwrlock(pthread_rwlock_t* rwlock, const struct timespec* abstime);
int pthread_rwlock_unlock(pthread_rwlock_t* rwlock);
int pthread_rwlockattr_init(pthread_rwlockattr_t* attr);
int pthread_rwlockattr_destroy(pthread_rwlockattr_t* attr);

int pthread_once(pthread_once_t* once_control, void (*init_routine)(void));

int   pthread_key_create(pthread_key_t* key, void (*destructor)(void*));
int   pthread_key_delete(pthread_key_t key);
void* pthread_getspecific(pthread_key_t key);
int   pthread_setspecific(pthread_key_t key, const void* value);

__END_EXTERN_C__

#endif
