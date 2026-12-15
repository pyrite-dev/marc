#include <stdio.h>
#include <stdarg.h>
#include <errno.h>

#include "_stdio.h"

struct vfprintf_state {
	FILE* stream;
	char  buf[128];
	int   len;
	int   err;
};

static void vfprintf_flush(struct vfprintf_state* state) {
	int done = 0;

	while(!state->err && done < state->len) {
		int r = state->stream->writefn(state->stream->cookie, state->buf + done, state->len - done);

		if(r < 0 && errno == EINTR) continue;

		if(r <= 0) {
			state->err = 1;
			break;
		}

		done += r;
	}

	state->len = 0;
}

static void helper(struct vfprintf_state* state, char c) {
	state->buf[state->len++] = c;

	if(state->len == sizeof(state->buf)) vfprintf_flush(state);
}

#define STATIC
#define FUNCNAME _vfwprintf
#define ARG1	 state
#define ARG1TYPE struct vfprintf_state*
#include "_vprintf.h"

int vfprintf(FILE* stream, const char* format, va_list ap) {
	if(stream == NULL) return -1;

	_stdio_init();

	if(stream->flags & _IO_COOKIE) {
		struct vfprintf_state state;
		int		      r;

		if(!(stream->flags & _IO_WRITE) || stream->writefn == NULL) return -1;

		state.stream = stream;
		state.len    = 0;
		state.err    = 0;

		r = _vfwprintf(&state, format, ap);

		vfprintf_flush(&state);

		return state.err ? -1 : r;
	}

	if(stream->fd < 0 || !(stream->flags & _IO_WRITE)) return -1;

	return vdprintf(stream->fd, format, ap);
}
