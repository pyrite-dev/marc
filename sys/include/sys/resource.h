#ifndef __SYS_RESOURCE_H__
#define __SYS_RESOURCE_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/time.h>

#define RUSAGE_SELF	0
#define RUSAGE_CHILDREN (-1)

struct rusage {
	struct timeval ru_utime;    /* user time used */
	struct timeval ru_stime;    /* system time used */
	long	       ru_maxrss;   /* max resident set size */
	long	       ru_ixrss;    /* integral shared memory size */
	long	       ru_idrss;    /* integral unshared data " */
	long	       ru_isrss;    /* integral unshared stack " */
	long	       ru_minflt;   /* page reclaims */
	long	       ru_majflt;   /* page faults */
	long	       ru_nswap;    /* swaps */
	long	       ru_inblock;  /* block input operations */
	long	       ru_oublock;  /* block output operations */
	long	       ru_msgsnd;   /* messages sent */
	long	       ru_msgrcv;   /* messages received */
	long	       ru_nsignals; /* signals received */
	long	       ru_nvcsw;    /* voluntary context switches */
	long	       ru_nivcsw;   /* involuntary " */
};

typedef quad_t rlim_t;

#define RLIMIT_CPU     0  /* cpu time in seconds */
#define RLIMIT_FSIZE   1  /* maximum file size */
#define RLIMIT_DATA    2  /* data size */
#define RLIMIT_STACK   3  /* stack size */
#define RLIMIT_CORE    4  /* core file size */
#define RLIMIT_RSS     5  /* resident set size */
#define RLIMIT_MEMLOCK 6  /* locked-in-memory address space */
#define RLIMIT_NPROC   7  /* number of processes */
#define RLIMIT_NOFILE  8  /* number of open files */
#define RLIMIT_VMEM    9  /* virtual memory size */
#define RLIMIT_SWAP    10 /* swap size */

#define RLIM_NLIMITS 11 /* number of resource limits */

#define RLIM_INFINITY (((u_quad_t)1 << 63) - 1)

struct rlimit {
	rlim_t rlim_cur; /* current (soft) limit */
	rlim_t rlim_max; /* maximum value for rlim_cur */
};

#define PRIO_PROCESS 0
#define PRIO_PGRP    1
#define PRIO_USER    2

#define PRIO_MIN (-20)
#define PRIO_MAX 19

__BEGIN_EXTERN_C__

int getpriority(int which, id_t who);
int setpriority(int which, id_t who, int prio);
int getrlimit(int resource, struct rlimit* rlp);
int setrlimit(int resource, const struct rlimit* rlp);
int getrusage(int who, struct rusage* rusage);

__END_EXTERN_C__

#endif
