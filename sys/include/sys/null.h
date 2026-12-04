#ifndef __SYS_NULL_H__
#define __SYS_NULL_H__

#include <sys/cdefs.h>
#include <sys/cdev.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct cdevsw null_cdevsw;
#endif

__END_EXTERN_C__

#endif
