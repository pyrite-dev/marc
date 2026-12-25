#ifndef __SYS_RANDOM_H__
#define __SYS_RANDOM_H__

#include <sys/cdefs.h>
#include <sys/cdev.h>

#include <stddef.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct cdevsw random_cdevsw;

void random_init(void);
void entropy_add(const void* data, size_t len, int credit);
void entropy_irq(unsigned int vector);
int  sys_getentropy(void* buf, size_t len);
#endif

__END_EXTERN_C__

#endif
