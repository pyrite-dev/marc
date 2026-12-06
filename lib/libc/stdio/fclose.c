#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "_stdio.h"

int fclose(FILE* stream) {
	int r = 0;

	if(stream == NULL) return EOF;

	_stdio_init();

	fflush(stream);

	if(stream->flags & _IO_COOKIE) {
		if(stream->closefn != NULL && stream->closefn(stream->cookie) != 0) r = EOF;

		if(stream->flags & _IO_DYNAMIC) {
			free(stream);

			return r;
		}

		stream->fd    = -1;
		stream->flags = 0;
		stream->ungot = EOF;

		return r;
	}

	if(stream->fd >= 0 && close(stream->fd) != 0) r = EOF;

	stream->fd    = -1;
	stream->flags = 0;
	stream->ungot = EOF;

	return r;
}
