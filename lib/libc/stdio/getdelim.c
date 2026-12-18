#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

ssize_t getdelim(char** lineptr, size_t* n, int delim, FILE* stream) {
	size_t cap;
	size_t len = 0;
	char*  buf;
	int    c;

	if(lineptr == NULL || n == NULL || stream == NULL) {
		errno = EINVAL;
		return -1;
	}
	buf = *lineptr;
	cap = *n;
	if(buf == NULL || cap == 0) {
		cap = 128;
		buf = malloc(cap);
		if(buf == NULL) {
			errno = ENOMEM;
			return -1;
		}
		*lineptr = buf;
		*n	 = cap;
	}
	for(;;) {
		c = fgetc(stream);
		if(c == EOF) {
			if(len == 0) return -1;
			break;
		}
		if(len + 1 >= cap) {
			size_t ncap = cap * 2;
			char*  nbuf;
			if(ncap <= cap) {
				errno = ENOMEM;
				return -1;
			}
			nbuf = realloc(buf, ncap);
			if(nbuf == NULL) {
				errno = ENOMEM;
				return -1;
			}
			buf	 = nbuf;
			cap	 = ncap;
			*lineptr = buf;
			*n	 = cap;
		}
		buf[len++] = (char)c;
		if(c == delim) break;
	}
	buf[len] = 0;
	return (ssize_t)len;
}
