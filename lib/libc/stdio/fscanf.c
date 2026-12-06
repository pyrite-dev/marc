#include <stdio.h>
#include <stdarg.h>

int fscanf(FILE* stream, const char* fmt, ...) {
	va_list ap;
	int	s;

	va_start(ap, fmt);
	s = vfscanf(stream, fmt, ap);
	va_end(ap);

	return s;
}
