#include <string.h>
#include <stdlib.h>
char* strndup(const char* s, size_t n) {
	size_t len = strnlen(s, n);
	char*  p   = malloc(len + 1);
	if(p == NULL) return NULL;
	memcpy(p, s, len);
	p[len] = 0;
	return p;
}
