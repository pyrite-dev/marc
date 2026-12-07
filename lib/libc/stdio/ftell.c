#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "_stdio.h"

long ftell(FILE* stream) {
	long pos;

	if(stream == NULL) return -1;

	_stdio_init();

	if(stream->flags & _IO_COOKIE) {
		if(stream->seekfn != NULL) return stream->seekfn(stream->cookie, 0, SEEK_CUR);

		return -1;
	}

	pos = lseek(stream->fd, 0, SEEK_CUR);

	if(pos < 0) return pos;

	pos -= (long)(stream->buf_len - stream->buf_pos);

	if(stream->ungot != EOF) pos -= 1;

	return pos;
}
