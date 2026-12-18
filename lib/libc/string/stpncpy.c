#include <string.h>
char* stpncpy(char* dst, const char* src, size_t n) {
	size_t i = 0;
	while(i < n && src[i] != 0) {
		dst[i] = src[i];
		i++;
	}
	if(i < n) dst[i] = 0;
	while(i < n) {
		dst[i] = 0;
		i++;
	}
	return dst + strnlen(dst, n);
}
