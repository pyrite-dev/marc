#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include "_stdio.h"

FILE* freopen(const char* path, const char* mode, FILE* stream) {
	int fileflags;
	int oflags;
	int fd;

	if(stream == NULL) {
		errno = EINVAL;
		return NULL;
	}

	if(_stdio_mode_flags(mode, &oflags, &fileflags) != 0) {
		errno = EINVAL;
		return NULL;
	}

	fclose(stream);

	fd = open(path, oflags);
	if(fd < 0) return NULL;

	stream->fd	= fd;
	stream->flags	= fileflags;
	stream->ungot	= EOF;
	stream->buf_pos = 0;
	stream->buf_len = 0;

	return stream;
}
