#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

int fpurge(FILE* stream) {
	long unread;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(stream->flags & _IO_COOKIE) {
		stream->ungot = EOF;
		return 0;
	}

	if(stream->flags & _IO_READ) {
		unread = (long)(stream->buf_len - stream->buf_pos);
		if(stream->ungot != EOF) unread++;

		if(unread > 0) lseek(stream->fd, -unread, SEEK_CUR);
	}

	stream->ungot	= EOF;
	stream->buf_pos = 0;
	stream->buf_len = 0;
	stream->flags &= ~(_IO_EOF | _IO_ERR);

	return 0;
}
