#include <string.h>

char* strtok_r(char* s, const char* delim, char** saveptr) {
	char* spanp;
	int c, sc;
	char* tok;

	if(s == NULL) s = *saveptr;
	if(s == NULL) return NULL;

cont:
	c = *s++;
	for(spanp = (char*)delim; (sc = *spanp++) != 0;) {
		if(c == sc) goto cont;
	}
	if(c == 0) {
		*saveptr = NULL;
		return NULL;
	}

	tok = s - 1;
	for(;;) {
		c = *s++;
		spanp = (char*)delim;
		do {
			if((sc = *spanp++) == c) {
				if(c == 0) s = NULL;
				else s[-1] = 0;
				*saveptr = s;
				return tok;
			}
		} while(sc != 0);
	}
}
