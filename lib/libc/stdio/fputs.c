#include <stdio.h>
#include <errno.h>
#include <string.h>

#include "_stdio.h"

int fputs(const char* str, FILE* stream) {
	int done = 0;
	int len;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_WRITE)) return EOF;

	len = strlen(str);

	if(stream->flags & _IO_COOKIE) {
		if(stream->writefn == NULL) return EOF;

		while(done < len) {
			int r = stream->writefn(stream->cookie, str + done, len - done);

			if(r < 0 && errno == EINTR) continue;

			if(r <= 0) {
				stream->flags |= _IO_ERR;
				return EOF;
			}

			done += r;
		}

		return done;
	}

	while(done < len) {
		int r = _stdio_write(stream->fd, str + done, len - done);

		if(r <= 0) {
			stream->flags |= _IO_ERR;
			return EOF;
		}

		done += r;
	}

	return done;
}

int puts(const char* str) {
	if(fputs(str, stdout) == EOF) return EOF;

	return fputc('\n', stdout) == EOF ? EOF : 0;
}
