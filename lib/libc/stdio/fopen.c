#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include "_stdio.h"

/* TODO: implement O_CREAT, O_TRUNC, and O_APPEND */
int _stdio_mode_flags(const char* mode, int* oflags, int* fileflags) {
	int plus = 0;
	int base;

	if(mode == NULL || *mode == '\0') return -1;

	base = *mode++;

	for(; *mode != '\0'; mode++) {
		switch(*mode) {
		case '+':
			plus = 1;
			break;
		case 'b':
			break;
		default:
			return -1;
		}
	}

	switch(base) {
	case 'r':
		*fileflags = _IO_READ;
		*oflags	   = O_RDONLY;
		break;
	case 'w':
	case 'a':
		*fileflags = _IO_WRITE;
		*oflags	   = O_WRONLY;
		break;
	default:
		return -1;
	}

	if(plus) {
		*fileflags |= (_IO_READ | _IO_WRITE);
		*oflags = O_RDWR;
	}

	return 0;
}

FILE* fdopen(int fd, const char* mode) {
	FILE* stream;
	int   fileflags;
	int   oflags;

	if(fd < 0) {
		errno = EBADF;
		return NULL;
	}

	if(_stdio_mode_flags(mode, &oflags, &fileflags) != 0) {
		errno = EINVAL;
		return NULL;
	}

	stream = _stdio_alloc();
	if(stream == NULL) {
		errno = EMFILE;
		return NULL;
	}

	stream->fd    = fd;
	stream->flags = fileflags;

	return stream;
}

FILE* fopen(const char* pathname, const char* mode) {
	FILE* stream;
	int   fileflags;
	int   oflags;
	int   fd;

	if(_stdio_mode_flags(mode, &oflags, &fileflags) != 0) {
		errno = EINVAL;
		return NULL;
	}

	fd = open(pathname, oflags);
	if(fd < 0) return NULL;

	stream = _stdio_alloc();
	if(stream == NULL) {
		close(fd);
		errno = EMFILE;
		return NULL;
	}

	stream->fd    = fd;
	stream->flags = fileflags;

	return stream;
}
