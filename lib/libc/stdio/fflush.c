#include <stdio.h>

#include "_stdio.h"

/* no-op since output is never buffered */
int fflush(FILE* stream) {
	int i;

	_stdio_init();

	if(stream == NULL) {
		for(i = 0; i < _IOB_MAX; i++) {
			if(_iob[i].fd >= 0) fflush(&_iob[i]);
		}

		return 0;
	}

	if(stream->flags & _IO_COOKIE) return 0;

	if(stream->flags & _IO_READ) {
		stream->buf_pos = 0;
		stream->buf_len = 0;
		stream->ungot	= EOF;
	}

	return 0;
}
