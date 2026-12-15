#ifndef __SYS_NET_ARCH_CC_H__
#define __SYS_NET_ARCH_CC_H__

#include <sys/cdefs.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include <errno.h>

#define SSIZE_MAX	     0x7fffffff
#define LWIP_NO_UNISTD_H     1

#define LWIP_TIMEVAL_PRIVATE 1
#define LWIP_ERRNO_INCLUDE   <errno.h>

#define LWIP_PLATFORM_DIAG(x) do { } while(0)
#define LWIP_PLATFORM_ASSERT(x) do { } while(0)

#define LWIP_RAND() lwip_rand()

typedef unsigned int sys_prot_t;

__BEGIN_EXTERN_C__

unsigned int lwip_rand(void);

__END_EXTERN_C__

#endif
