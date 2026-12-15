#include <stdio.h>
#include <errno.h>

#include "_stdio.h"

int fgetc(FILE* stream) {
	int n;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_READ)) return EOF;

	if(stream->ungot != EOF) {
		n	      = stream->ungot;
		stream->ungot = EOF;

		return n;
	}

	if(stream->flags & _IO_COOKIE) {
		unsigned char ch;

		if(stream->readfn == NULL) return EOF;

		do {
			n = stream->readfn(stream->cookie, (char*)&ch, 1);
		} while(n < 0 && errno == EINTR);

		if(n <= 0) {
			stream->flags |= (n == 0 ? _IO_EOF : _IO_ERR);
			return EOF;
		}

		return ch;
	}

	if(stream->buf_pos >= stream->buf_len) {
		n = _stdio_read(stream->fd, stream->buf, sizeof(stream->buf));

		if(n <= 0) {
			stream->flags |= (n == 0 ? _IO_EOF : _IO_ERR);
			return EOF;
		}

		stream->buf_len = n;
		stream->buf_pos = 0;
	}

	return stream->buf[stream->buf_pos++];
}

int getc(FILE* stream) {
	return fgetc(stream);
}

int getchar(void) {
	return fgetc(stdin);
}

int ungetc(int c, FILE* stream) {
	if(c == EOF || stream == NULL) return EOF;

	_stdio_init();

	if(stream->ungot != EOF) return EOF;

	stream->ungot = c;
	stream->flags &= ~_IO_EOF;

	return c;
}
