#include <stdio.h>

char* gets(char* str) {
	int   c;
	char* p;

	if(str == NULL) return NULL;

	p = str;
	while((c = fgetc(stdin)) != EOF) {
		if(c == '\n') break;
		*p++ = (char)c;
	}

	if(c == EOF && p == str) return NULL;

	*p = '\0';

	return str;
}
