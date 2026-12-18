#ifndef __SYS_PARAM_H__
#define __SYS_PARAM_H__

#include <machine/param.h>

#include <limits.h>

/* The kernel tick rate (GENERIC pit speed). */
#define HZ 1000

#define MAXPATHLEN PATH_MAX
#define MAXBSIZE   8192

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

#ifndef howmany
#define howmany(x, y) (((x) + ((y) - 1)) / (y))
#endif

#define MAXHOSTNAMELEN 32
#define MAXNAMLEN      PATH_MAX

#define LOGIN_NAME_MAX 32
#define MAXLOGNAME     LOGIN_NAME_MAX

#define NFILE  128
#define NOFILE NFILE

#endif
