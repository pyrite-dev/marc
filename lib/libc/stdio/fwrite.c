#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

size_t fwrite(const void* ptr, size_t size, size_t nmemb, FILE* stream) {
	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_WRITE)) return EOF;

	return write(stream->fd, ptr, size * nmemb);
}
