#include <stdio.h>
#include <stdarg.h>

int sscanf(const char* str, const char* fmt, ...) {
	va_list ap;
	int	s;

	va_start(ap, fmt);
	s = vsscanf(str, fmt, ap);
	va_end(ap);

	return s;
}
