#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

#include <sys/stat.h>

char* mkdtemp(char* tmpl) {
	static const char letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
	size_t		  len;
	int		  i;

	if(tmpl == NULL) {
		errno = EINVAL;
		return NULL;
	}
	len = strlen(tmpl);
	if(len < 6 || strcmp(tmpl + len - 6, "XXXXXX") != 0) {
		errno = EINVAL;
		return NULL;
	}

	for(i = 0; i < 1000; i++) {
		unsigned int v = (unsigned int)i * 1664525u + 1013904223u;
		size_t	     j;
		for(j = 0; j < 6; j++) {
			tmpl[len - 6 + j] = letters[v % 62];
			v		  = v / 62 + j * 131u;
		}
		if(mkdir(tmpl, 0700) == 0) return tmpl;
		if(errno != EEXIST) return NULL;
	}
	errno = EEXIST;
	return NULL;
}
