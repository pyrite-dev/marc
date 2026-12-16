#include <string.h>
size_t strxfrm(char* dst, const char* src, size_t n) {
	size_t len = strlen(src);
	if(n != 0) {
		size_t copy = len < n - 1 ? len : n - 1;
		memcpy(dst, src, copy);
		dst[copy] = 0;
	}
	return len;
}
