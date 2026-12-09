#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

size_t fwrite(const void* ptr, size_t size, size_t nmemb, FILE* stream) {
	size_t total;
	int    n;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_WRITE)) return EOF;

	if(size == 0 || nmemb == 0) return 0;

	total = size * nmemb;

	if(stream->flags & _IO_COOKIE) {
		if(stream->writefn == NULL) return 0;

		n = stream->writefn(stream->cookie, ptr, total);

		if(n < 0) {
			stream->flags |= _IO_ERR;
			return 0;
		}

		return n / size;
	}

	n = write(stream->fd, ptr, total);

	if(n < 0) {
		stream->flags |= _IO_ERR;
		return 0;
	}

	return n / size;
}
