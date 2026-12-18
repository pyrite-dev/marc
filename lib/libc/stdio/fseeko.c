#include <stdio.h>
int fseeko(FILE* stream, off_t offset, int whence) {
	return fseek(stream, (long)offset, whence);
}
