#include <string.h>
void* memccpy(void* dst, const void* src, int c, size_t n) {
	unsigned char*	     d = dst;
	const unsigned char* s = src;
	while(n--) {
		*d++ = *s;
		if(*s++ == (unsigned char)c) return d;
	}
	return NULL;
}
