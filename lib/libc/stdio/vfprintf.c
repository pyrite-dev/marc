#include <stdio.h>
#include <stdarg.h>

#include "_stdio.h"

int vfprintf(FILE* stream, const char* format, va_list ap) {
	if(stream == NULL) return -1;

	_stdio_init();

	if(stream->fd < 0 || !(stream->flags & _IO_WRITE)) return -1;

	return vdprintf(stream->fd, format, ap);
}
