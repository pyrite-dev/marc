#include <stdio.h>
#include <stdarg.h>

int scanf(const char* fmt, ...) {
	va_list ap;
	int	s;

	va_start(ap, fmt);
	s = vscanf(fmt, ap);
	va_end(ap);

	return s;
}
