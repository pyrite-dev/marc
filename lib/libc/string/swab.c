#include <strings.h>

void swab(const void* src, void* dst, ssize_t n) {
	const unsigned char* s = src;
	unsigned char*	     d = dst;
	unsigned char	     c;
	ssize_t		     i;

	for(i = 0; i + 1 < n; i += 2) {
		c	 = s[i];
		d[i]	 = s[i + 1];
		d[i + 1] = c;
	}
}
