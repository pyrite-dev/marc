#include <stdio.h>
#include <errno.h>

#include "_stdio.h"

size_t fwrite(const void* ptr, size_t size, size_t nmemb, FILE* stream) {
	size_t total;
	size_t done;
	int    n;

	if(stream == NULL) return EOF;

	_stdio_init();

	if(!(stream->flags & _IO_WRITE)) return EOF;

	if(size == 0 || nmemb == 0) return 0;

	total = size * nmemb;
	done  = 0;

	if(stream->flags & _IO_COOKIE) {
		if(stream->writefn == NULL) return 0;

		while(done < total) {
			n = stream->writefn(stream->cookie, (const char*)ptr + done, total - done);

			if(n < 0 && errno == EINTR) continue;

			if(n <= 0) {
				stream->flags |= _IO_ERR;
				break;
			}

			done += (size_t)n;
		}

		return done / size;
	}

	while(done < total) {
		n = _stdio_write(stream->fd, (const char*)ptr + done, total - done);

		if(n <= 0) {
			stream->flags |= _IO_ERR;
			break;
		}

		done += (size_t)n;
	}

	return done / size;
}
