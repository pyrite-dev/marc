#include <string.h>

char* strncat(char* s1, const char* s2, size_t n) {
	char* s = s1;

	while(*s != '\0') s++;
	while(n > 0 && *s2 != '\0') {
		*s++ = *s2++;
		n--;
	}
	*s = '\0';

	return s1;
}
