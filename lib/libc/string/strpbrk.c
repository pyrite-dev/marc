#include <string.h>

char* strpbrk(const char* s, const char* accept) {
	const char* a;

	for(; *s != '\0'; s++) {
		for(a = accept; *a != '\0'; a++) {
			if(*s == *a) return (char*)s;
		}
	}

	return NULL;
}
