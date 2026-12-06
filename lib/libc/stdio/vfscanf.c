#include <stdio.h>
#include <stdarg.h>

static int in_getc(FILE* stream) {
	return fgetc(stream);
}

static void in_ungetc(FILE* stream, int c) {
	if(c != EOF) ungetc(c, stream);
}

#define STATIC
#define FUNCNAME _vfscanf
#define ARG1	 stream
#define ARG1TYPE FILE*
#include "_vscanf.h"

int vfscanf(FILE* stream, const char* format, va_list ap) {
	if(stream == NULL) return EOF;

	return _vfscanf(stream, format, ap);
}
