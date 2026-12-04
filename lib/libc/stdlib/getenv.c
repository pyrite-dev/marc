#include <stddef.h>
#include <stdlib.h>
#include <string.h>

char** environ;
char*  __progname;

char* getenv(const char* name) {
	int    i;
	size_t len;

	if(environ == NULL || name == NULL) return NULL;

	len = strlen(name);

	for(i = 0; environ[i] != NULL; i++) {
		if(strncmp(environ[i], name, len) == 0 && environ[i][len] == '=') return environ[i] + len + 1;
	}

	return NULL;
}
