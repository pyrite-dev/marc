#ifndef __LIBC_STDIO_H__
#define __LIBC_STDIO_H__

#include <stdio.h>

#define _IOB_MAX 120

void  _stdio_init(void);
FILE* _stdio_alloc(void);
int   _stdio_mode_flags(const char* mode, int* oflags, int* fileflags);
int   _stdio_read(int fd, void* buf, int n);
int   _stdio_write(int fd, const void* buf, int n);

#endif
