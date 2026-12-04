#ifndef __SYS_PARAM_H__
#define __SYS_PARAM_H__

#include <machine/param.h>

#include <limits.h>

/* The kernel tick rate (GENERIC pit speed). */
#define HZ 1000

#define MAXPATHLEN PATH_MAX

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#ifndef howmany
#define howmany(x, y) (((x) + ((y) - 1)) / (y))
#endif

#endif
