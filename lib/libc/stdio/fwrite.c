#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

size_t fwrite(const void* ptr, size_t size, size_t nmemb, FILE* stream) {
	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_WRITE)) return EOF;

	if(stream->flags & _IO_COOKIE) {
		int n;

		if(stream->writefn == NULL) return 0;

		n = stream->writefn(stream->cookie, ptr, size * nmemb);

		if(n < 0) {
			stream->flags |= _IO_ERR;
			return 0;
		}

		return n;
	}

	return write(stream->fd, ptr, size * nmemb);
}
