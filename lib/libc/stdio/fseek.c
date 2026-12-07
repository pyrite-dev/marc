#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "_stdio.h"

int fseek(FILE* stream, long offset, int whence) {
	if(stream == NULL) return -1;

	_stdio_init();

	if(stream->flags & _IO_COOKIE) {
		if(stream->seekfn != NULL) stream->seekfn(stream->cookie, offset, whence);

		stream->ungot = EOF;
		stream->flags &= ~(_IO_EOF | _IO_ERR);

		return -1;
	}

	if(whence == SEEK_CUR) {
		/* elative seek must measure from the logical stream position.... */
		offset += lseek(stream->fd, 0, SEEK_CUR) - (long)(stream->buf_len - stream->buf_pos) - (stream->ungot != EOF ? 1 : 0);
		whence = SEEK_SET;
	}

	stream->ungot	= EOF;
	stream->buf_pos = 0;
	stream->buf_len = 0;
	stream->flags &= ~(_IO_EOF | _IO_ERR);

	if(lseek(stream->fd, offset, whence) < 0) return -1;

	return 0;
}
