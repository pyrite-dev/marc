#include <stdio.h>
#include <errno.h>
#include <unistd.h>

#include "_stdio.h"

FILE  _iob[_IOB_MAX];
FILE* stdin  = &_iob[0];
FILE* stdout = &_iob[1];
FILE* stderr = &_iob[2];

static int stdio_inited;

void _stdio_init(void) {
	int i;

	if(stdio_inited) return;

	stdio_inited = 1;

	for(i = 0; i < _IOB_MAX; i++) {
		_iob[i].fd    = -1;
		_iob[i].ungot = EOF;
		_iob[i].wide  = 0;
	}

	_iob[0].fd    = 0;
	_iob[0].flags = _IO_READ;
	_iob[1].fd    = 1;
	_iob[1].flags = _IO_WRITE;
	_iob[2].fd    = 2;
	_iob[2].flags = _IO_WRITE;
}

FILE* _stdio_alloc(void) {
	int i;

	_stdio_init();

	for(i = 3; i < _IOB_MAX; i++) {
		if(_iob[i].fd < 0) {
			_iob[i].flags	= 0;
			_iob[i].ungot	= EOF;
			_iob[i].buf_pos = 0;
			_iob[i].buf_len = 0;
			_iob[i].wide	= 0;

			return &_iob[i];
		}
	}

	return NULL;
}

int _stdio_read(int fd, void* buf, int n) {
	int r;

	do {
		r = read(fd, buf, n);
	} while(r < 0 && errno == EINTR);

	return r;
}

int _stdio_write(int fd, const void* buf, int n) {
	int r;

	do {
		r = write(fd, buf, n);
	} while(r < 0 && errno == EINTR);

	return r;
}
