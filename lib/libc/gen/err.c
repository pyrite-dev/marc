#include <err.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

extern char* __progname;

void verr(int eval, const char* fmt, va_list va) {
	fprintf(stderr, "%s: ", __progname);

	if(fmt != NULL) vfprintf(stderr, fmt, va);

	fprintf(stderr, ": %s\n", strerror(errno));

	exit(eval);
}

void err(int eval, const char* fmt, ...) {
	va_list va;

	va_start(va, fmt);
	verr(eval, fmt, va);
	va_end(va);
}

void verrx(int eval, const char* fmt, va_list va) {
	fprintf(stderr, "%s: ", __progname);

	if(fmt != NULL) vfprintf(stderr, fmt, va);

	fprintf(stderr, "\n");

	exit(eval);
}

void errx(int eval, const char* fmt, ...) {
	va_list va;

	va_start(va, fmt);
	verrx(eval, fmt, va);
	va_end(va);
}

void vwarn(const char* fmt, va_list va) {
	fprintf(stderr, "%s: ", __progname);

	if(fmt != NULL) vfprintf(stderr, fmt, va);

	fprintf(stderr, ": %s\n", strerror(errno));
}

void warn(const char* fmt, ...) {
	va_list va;

	va_start(va, fmt);
	vwarn(fmt, va);
	va_end(va);
}

void vwarnx(const char* fmt, va_list va) {
	fprintf(stderr, "%s: ", __progname);

	if(fmt != NULL) vfprintf(stderr, fmt, va);

	fprintf(stderr, "\n");
}

void warnx(const char* fmt, ...) {
	va_list va;

	va_start(va, fmt);
	vwarnx(fmt, va);
	va_end(va);
}
