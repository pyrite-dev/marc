#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

int fclose(FILE* stream) {
	int r = 0;

	if(stream == NULL) return EOF;

	_stdio_init();

	fflush(stream);

	if(stream->fd >= 0 && close(stream->fd) != 0) r = EOF;

	stream->fd    = -1;
	stream->flags = 0;
	stream->ungot = EOF;

	return r;
}
