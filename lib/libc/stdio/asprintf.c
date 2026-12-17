#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

int vasprintf(char** strp, const char* format, va_list ap) {
	va_list ap1;
	va_list ap2;
	char*	buf;
	int	n;

	if(strp == NULL) return -1;

	va_copy(ap1, ap);
	n = vsnprintf(NULL, 0, format, ap1);
	va_end(ap1);
	if(n < 0) return -1;

	buf = malloc((size_t)n + 1);
	if(buf == NULL) return -1;

	va_copy(ap2, ap);
	vsnprintf(buf, (size_t)n + 1, format, ap2);
	va_end(ap2);

	*strp = buf;
	return n;
}

int asprintf(char** strp, const char* format, ...) {
	va_list ap;
	int	r;

	va_start(ap, format);
	r = vasprintf(strp, format, ap);
	va_end(ap);

	return r;
}
