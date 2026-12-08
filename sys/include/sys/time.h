#ifndef __SYS_TIME_H__
#define __SYS_TIME_H__

#include <sys/cdefs.h>
#include <sys/types.h>

typedef long time_t;

struct timeval {
	time_t tv_sec;
	long   tv_usec;
};

struct timespec {
	time_t tv_sec;
	long   tv_nsec;
};

#define TIMESPEC_TO_TIMEVAL(tv, ts) \
	{ \
		(tv)->tv_sec  = (ts)->tv_sec; \
		(tv)->tv_usec = (ts)->tv_nsec / 1000; \
	}

#define timerclear(tvp)         (tvp)->tv_sec = (tvp)->tv_usec = 0
#define timerisset(tvp)         ((tvp)->tv_sec || (tvp)->tv_usec)
#define timercmp(tvp, uvp, cmp)                                         \
        (((tvp)->tv_sec == (uvp)->tv_sec) ?                             \
            ((tvp)->tv_usec cmp (uvp)->tv_usec) :                       \
            ((tvp)->tv_sec cmp (uvp)->tv_sec))

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern int hz;

extern volatile unsigned long ticks;

void	      microtime(struct timeval* tv);
unsigned long ticktime(unsigned int ms);

int sys_gettimeofday(struct timeval* tv, void* tzp);
#endif

int gettimeofday(struct timeval* tv, void* tzp);
int utimes(const char* path, const struct timeval* times);

__END_EXTERN_C__

#endif
