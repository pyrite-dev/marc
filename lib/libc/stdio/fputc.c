#include <stdio.h>
#include <errno.h>

#include "_stdio.h"

int fputc(int c, FILE* stream) {
	unsigned char ch = (unsigned char)c;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_WRITE)) return EOF;

	if(stream->flags & _IO_COOKIE) {
		int r;

		if(stream->writefn == NULL) {
			stream->flags |= _IO_ERR;
			return EOF;
		}

		do {
			r = stream->writefn(stream->cookie, (const char*)&ch, 1);
		} while(r < 0 && errno == EINTR);

		if(r != 1) {
			stream->flags |= _IO_ERR;
			return EOF;
		}

		return ch;
	}

	if(_stdio_write(stream->fd, &ch, 1) != 1) {
		stream->flags |= _IO_ERR;
		return EOF;
	}

	return ch;
}

int putc(int c, FILE* stream) {
	return fputc(c, stream);
}

int putchar(int c) {
	return fputc(c, stdout);
}
