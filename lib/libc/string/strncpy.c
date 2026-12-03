#include <string.h>

char* strncpy(char* dst, const char* src, size_t n) {
	char* d = dst;

	while(n > 0 && *src != '\0') {
		*d++ = *src++;
		n--;
	}

	while(n > 0) {
		*d++ = '\0';
		n--;
	}

	return dst;
}
