#include <stdio.h>
#include <stdarg.h>

struct vsscanf_state {
	const char* p;
};

static int in_getc(struct vsscanf_state* state) {
	if(*state->p == 0) return EOF;

	return (unsigned char)*state->p++;
}

static void in_ungetc(struct vsscanf_state* state, int c) {
	if(c != EOF) state->p--;
}

#define STATIC
#define FUNCNAME _vsscanf
#define ARG1	 state
#define ARG1TYPE struct vsscanf_state*
#include "_vscanf.h"

int vsscanf(const char* str, const char* format, va_list ap) {
	struct vsscanf_state state;

	state.p = str;

	return _vsscanf(&state, format, ap);
}
