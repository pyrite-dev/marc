#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

int fputc(int c, FILE* stream) {
	unsigned char ch = (unsigned char)c;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_WRITE)) return EOF;

	if(write(stream->fd, &ch, 1) != 1) {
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
