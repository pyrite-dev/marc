#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

long ftell(FILE* stream){
	if(stream == NULL) return -1;

	_stdio_init();

	if(stream->flags & _IO_COOKIE) {
		if(stream->seekfn != NULL) return stream->seekfn(stream->cookie, 0, SEEK_CUR);

		return -1;
	}

	return lseek(stream->fd, 0, SEEK_CUR);
}
