#include <errno.h>
#include <stdio.h>
#include <unistd.h>

#include "_stdio.h"

size_t fread(void* ptr, size_t size, size_t nmemb, FILE* stream) {
	size_t total;
	size_t done;
	int    n;

	if(stream == NULL) return 0;

	_stdio_init();

	if(!(stream->flags & _IO_READ)) return 0;

	if(size == 0 || nmemb == 0) return 0;

	total = size * nmemb;
	done  = 0;

	/* drain pushback and read-ahead before touching the fd */
	if(stream->ungot != EOF) {
		((char*)ptr)[done++] = (char)stream->ungot;
		stream->ungot	     = EOF;
	}
	while(done < total && stream->buf_pos < stream->buf_len)
		((char*)ptr)[done++] = stream->buf[stream->buf_pos++];
	if(done == total) return done / size;

	if(stream->flags & _IO_COOKIE) {
		if(stream->readfn == NULL) return 0;

		if(stream->ungot != EOF && done < total) {
			((unsigned char*)ptr)[done++] = (unsigned char)stream->ungot;
			stream->ungot		      = EOF;
		}

		while(done < total) {
			n = stream->readfn(stream->cookie, (char*)ptr + done, total - done);

			if(n < 0 && errno == EINTR) continue;

			if(n <= 0) {
				stream->flags |= (n == 0 ? _IO_EOF : _IO_ERR);
				break;
			}

			done += (size_t)n;
		}

		return done / size;
	}

	if(stream->ungot != EOF && done < total) {
		((unsigned char*)ptr)[done++] = (unsigned char)stream->ungot;
		stream->ungot		      = EOF;
	}

	while(done < total && stream->buf_pos < stream->buf_len) {
		((unsigned char*)ptr)[done++] = stream->buf[stream->buf_pos++];
	}

	if(stream->buf_pos >= stream->buf_len) {
		stream->buf_pos = 0;
		stream->buf_len = 0;
	}

	while(done < total) {
		n = _stdio_read(stream->fd, (char*)ptr + done, total - done);

		if(n < 0) {
			stream->flags |= _IO_ERR;
			break;
		}

		if(n == 0) {
			stream->flags |= _IO_EOF;
			break;
		}

		done += (size_t)n;
	}

	return done / size;
}
