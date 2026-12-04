#ifndef __ERR_H__
#define __ERR_H__

#include <sys/cdefs.h>

__BEGIN_EXTERN_C__

void err(int eval, const char* fmt, ...);
void errx(int eval, const char* fmt, ...);

__END_EXTERN_C__

#endif
