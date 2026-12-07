#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "_stdio.h"

int fseek(FILE* stream, long offset, int whence){
	if(stream == NULL) return -1;

	_stdio_init();

	if(stream->flags & _IO_COOKIE) {
		if(stream->seekfn != NULL) stream->seekfn(stream->cookie, offset, whence);

		stream->ungot = EOF;
		stream->flags &= ~(_IO_EOF | _IO_ERR);

		return -1;
	}

	stream->ungot	= EOF;
	stream->buf_pos = lseek(stream->fd, offset, whence);
	stream->buf_len = 0;
	stream->flags &= ~(_IO_EOF | _IO_ERR);

	return 0;
}
