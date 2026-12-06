#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

size_t fread(void* ptr, size_t size, size_t nmemb, FILE* stream) {
	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_READ)) return EOF;

	if(stream->flags & _IO_COOKIE) {
		int n;

		if(stream->readfn == NULL) return 0;

		n = stream->readfn(stream->cookie, ptr, size * nmemb);

		if(n <= 0) {
			stream->flags |= (n == 0 ? _IO_EOF : _IO_ERR);
			return 0;
		}

		return n;
	}

	return read(stream->fd, ptr, size * nmemb);
}
