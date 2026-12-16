#include <stdio.h>
int fgetpos(FILE* stream, fpos_t* pos) {
	long p;
	if(stream == NULL || pos == NULL) return -1;
	p = ftell(stream);
	if(p < 0) return -1;
	*pos = p;
	return 0;
}
