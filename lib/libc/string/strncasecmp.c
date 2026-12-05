#include <string.h>
#include <ctype.h>

int strncasecmp(const char* s1, const char* s2, size_t n) {
	while(n > 0) {
		if(*s1 != *s2) return (unsigned char)tolower(*s1) - (unsigned char)tolower(*s2);
		if(*s1 == '\0') return 0;

		s1++;
		s2++;
		n--;
	}

	return 0;
}
