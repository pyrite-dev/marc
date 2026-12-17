#ifndef __SYS_TIMES_H__
#define __SYS_TIMES_H__

#ifndef __CLOCK_T_DEFINED
#define __CLOCK_T_DEFINED
typedef long clock_t;
#endif

#include <sys/cdefs.h>
#include <sys/types.h>

struct tms {
	clock_t tms_utime;
	clock_t tms_stime;
	clock_t tms_cutime;
	clock_t tms_cstime;
};

__BEGIN_EXTERN_C__

clock_t times(struct tms* buf);

#ifdef __KERNEL__
int sys_times(struct tms* buf);
#endif

__END_EXTERN_C__

#endif
