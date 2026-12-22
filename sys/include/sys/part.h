#ifndef __SYS_PART_H__
#define __SYS_PART_H__

typedef int (*part_register_t)(void* cookie, unsigned int start, unsigned int nsectors, unsigned int type);

#include <sys/cdefs.h>
#include <sys/types.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
int part_scan(dev_t dev, part_register_t fn, void* cookie);
#endif

__END_EXTERN_C__

#endif
