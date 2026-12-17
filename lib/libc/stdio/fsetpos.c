#include <stdio.h>
int fsetpos(FILE* stream, const fpos_t* pos) {
	if(stream == NULL || pos == NULL) return -1;
	return fseek(stream, *pos, SEEK_SET);
}
