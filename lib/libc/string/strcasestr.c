#include <ctype.h>
#include <string.h>

char* strcasestr(const char* haystack, const char* needle) {
	size_t nlen = strlen(needle);

	if(nlen == 0) return (char*)haystack;
	for(; *haystack != '\0'; haystack++) {
		size_t i;
		for(i = 0; i < nlen; i++) {
			if(haystack[i] == '\0') return NULL;
			if(tolower((unsigned char)haystack[i]) !=
			   tolower((unsigned char)needle[i]))
				break;
		}
		if(i == nlen) return (char*)haystack;
	}
	return NULL;
}
