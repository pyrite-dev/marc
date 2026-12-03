#include <stdio.h>

int feof(FILE* stream) {
	if(stream == NULL) return 0;

	return (stream->flags & _IO_EOF) != 0;
}

int ferror(FILE* stream) {
	if(stream == NULL) return 0;

	return (stream->flags & _IO_ERR) != 0;
}

void clearerr(FILE* stream) {
	if(stream == NULL) return;

	stream->flags &= ~(_IO_EOF | _IO_ERR);
}
