#include <stdio.h>
#include <stdlib.h>

char* fgetln(FILE* stream, size_t* len) {
	static char*  buf     = NULL;
	static size_t bufsize = 0;
	size_t	      n	      = 0;
	int	      c;

	if(stream == NULL) {
		if(len != NULL) *len = 0;
		return NULL;
	}

	for(;;) {
		c = fgetc(stream);
		if(c == EOF) break;

		/* Room for the new character and the terminator. */
		if(n + 2 > bufsize) {
			size_t nsize = bufsize == 0 ? 128 : bufsize * 2;
			char*  nbuf;

			if(buf == NULL) nbuf = malloc(nsize);
			else
				nbuf = realloc(buf, nsize);
			if(nbuf == NULL) {
				if(len != NULL) *len = 0;
				return NULL;
			}
			buf	= nbuf;
			bufsize = nsize;
		}

		buf[n++] = (char)c;
		if(c == '\n') break;
	}

	/* EOF with nothing read. A partial final line without '\n'
	   is returned above, not dropped. */
	if(n == 0) {
		if(len != NULL) *len = 0;
		return NULL;
	}

	buf[n] = '\0';
	if(len != NULL) *len = n;
	return buf;
}
