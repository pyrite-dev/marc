#include <stdio.h>

char* fgets(char* str, int size, FILE* stream) {
	int i = 0;
	int c;

	if(str == NULL || size <= 0) return NULL;
	if(size == 1) {
		str[0] = '\0';
		return str;
	}

	while(i < size - 1) {
		c = fgetc(stream);
		if(c == EOF) break;

		str[i++] = (char)c;

		if(c == '\n') break;
	}

	if(i == 0) return NULL;

	str[i] = '\0';

	return str;
}
