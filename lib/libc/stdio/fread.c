#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

size_t fread(void* ptr, size_t size, size_t nmemb, FILE* stream) {
	size_t total;
	int    n;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_READ)) return EOF;

	if(size == 0 || nmemb == 0) return 0;

	total = size * nmemb;

	if(stream->flags & _IO_COOKIE) {
		if(stream->readfn == NULL) return 0;

		n = stream->readfn(stream->cookie, ptr, total);

		if(n <= 0) {
			stream->flags |= (n == 0 ? _IO_EOF : _IO_ERR);
			return 0;
		}

		return n / size;
	}

	n = read(stream->fd, ptr, total);

	if(n <= 0) {
		stream->flags |= (n == 0 ? _IO_EOF : _IO_ERR);
		return 0;
	}

	if((size_t)n < total) stream->flags |= _IO_EOF;

	return n / size;
}
