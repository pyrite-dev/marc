#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

void rewind(FILE* stream) {
	if(stream == NULL) return;

	_stdio_init();

	if(stream->flags & _IO_COOKIE) {
		if(stream->seekfn != NULL) stream->seekfn(stream->cookie, 0, SEEK_SET);

		stream->ungot = EOF;
		stream->flags &= ~(_IO_EOF | _IO_ERR);

		return;
	}

	stream->ungot	= EOF;
	stream->buf_pos = 0;
	stream->buf_len = 0;
	stream->flags &= ~(_IO_EOF | _IO_ERR);

	lseek(stream->fd, 0, SEEK_SET);
}
