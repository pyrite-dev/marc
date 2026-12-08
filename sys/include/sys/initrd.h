#ifndef __SYS_INITRD_H__
#define __SYS_INITRD_H__

#include <sys/cdefs.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
/* NULL if initrd was not passed */
extern void* initrd_start;
extern void* initrd_end;
#endif

__END_EXTERN_C__

#endif
