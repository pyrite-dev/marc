#ifndef __SYS_CDEFS_H__
#define __SYS_CDEFS_H__

#if defined(__cplusplus)
#define __BEGIN_EXTERN_C__ extern "C" {
#define __END_EXTERN_C__   }
#else
#define __BEGIN_EXTERN_C__
#define __END_EXTERN_C__
#endif

#ifndef __Marc__
#define __Marc__
#endif

#ifndef __RCSID
#define __RCSID(x)
#endif

#ifndef __UNCONST
#define __UNCONST(a) ((void*)(unsigned long)(const void*)(a))
#endif

#ifndef __dead
#define __dead __attribute__((__noreturn__))
#endif

#ifndef __unused
#define __unused __attribute__((__unused__))
#endif

#ifndef __printflike
#define __printflike(fmtarg, firstvararg) \
	__attribute__((__format__(__printf__, fmtarg, firstvararg)))
#endif

#ifndef __restrict
#define __restrict restrict
#endif

#define __packed __attribute__((__packed__))

#define __BARRIER__() __asm__ __volatile__("" ::: "memory");

#if defined(__i960__) || defined(__i386__)
#ifndef __LITTLE_ENDIAN__
#define __LITTLE_ENDIAN__
#endif
#elif defined(__m68k__)
#ifndef __BIG_ENDIAN__
#define __BIG_ENDIAN__
#endif
#else
#error "unknown architecture: add its byte order to sys/cdefs.h"
#endif

#endif
