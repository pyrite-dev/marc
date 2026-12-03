#include <string.h>

char* strrchr(const char* s1, int c) {
	const char* last = NULL;

	while(*s1 != '\0') {
		if(*s1 == c) last = s1;
		s1++;
	}

	if(c == '\0') return (char*)s1;

	return (char*)last;
}
