#ifndef __STRINGS_H__
#define __STRINGS_H__

#include <sys/cdefs.h>

#include <stddef.h>
#include <sys/types.h>

__BEGIN_EXTERN_C__

int  strcasecmp(const char* s1, const char* s2);
int  strncasecmp(const char* s1, const char* s2, size_t n);
void swab(const void* src, void* dst, ssize_t n);

__END_EXTERN_C__

#endif
