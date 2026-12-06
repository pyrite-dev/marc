#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

#include "_stdio.h"

FILE* funopen(const void* cookie, int (*readfn)(void*, char*, int), int (*writefn)(void*, const char*, int), long (*seekfn)(void*, long, int), int (*closefn)(void*)) {
	FILE* stream;

	if(readfn == NULL && writefn == NULL) {
		errno = EINVAL;
		return NULL;
	}

	stream = malloc(sizeof(FILE));
	if(stream == NULL) return NULL;

	stream->fd	= -1;
	stream->flags	= _IO_COOKIE | _IO_DYNAMIC;
	stream->ungot	= EOF;
	stream->buf_pos = 0;
	stream->buf_len = 0;

	if(readfn != NULL) stream->flags |= _IO_READ;
	if(writefn != NULL) stream->flags |= _IO_WRITE;

	stream->cookie	= (void*)cookie;
	stream->readfn	= readfn;
	stream->writefn = writefn;
	stream->seekfn	= seekfn;
	stream->closefn = closefn;

	return stream;
}
