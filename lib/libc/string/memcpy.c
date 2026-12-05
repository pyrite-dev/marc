#include <string.h>

void* memcpy(void* s1, const void* s2, size_t n) {
	unsigned char*	     d = s1;
	const unsigned char* s = s2;

	/* word-copy only when source and dest share alignment */
	if(((unsigned long)d & 3) == ((unsigned long)s & 3)) {
		while(n > 0 && ((unsigned long)d & 3) != 0) {
			*d++ = *s++;
			n--;
		}
		{
			unsigned long*	     dw = (unsigned long*)d;
			const unsigned long* sw = (const unsigned long*)s;

			while(n >= 4) {
				*dw++ = *sw++;
				n -= 4;
			}
			d = (unsigned char*)dw;
			s = (const unsigned char*)sw;
		}
	}
	while(n--) *d++ = *s++;
	return s1;
}
