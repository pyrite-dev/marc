#include <stdio.h>

#include "_stdio.h"

int fileno(FILE* stream) {
	if(stream == NULL) return -1;

	_stdio_init();

	return stream->fd;
}
