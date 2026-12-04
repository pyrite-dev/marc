#ifndef __ERR_H__
#define __ERR_H__

#include <sys/cdefs.h>

#include <stdarg.h>

__BEGIN_EXTERN_C__

void err(int eval, const char* fmt, ...);
void verr(int eval, const char* fmt, va_list va);
void errx(int eval, const char* fmt, ...);
void verrx(int eval, const char* fmt, va_list va);
void warn(const char* fmt, ...);
void vwarn(const char* fmt, va_list va);
void warnx(const char* fmt, ...);
void vwarnx(const char* fmt, va_list va);

__END_EXTERN_C__

#endif
