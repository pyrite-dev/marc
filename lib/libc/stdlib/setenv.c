#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int environ_malloced = 0;

int setenv(const char* name, const char* value, int overwrite) {
	size_t namelen;
	size_t vallen;
	size_t i;
	size_t n;
	char*  entry;
	char** newenv;

	if(name == NULL || *name == '\0' || strchr(name, '=') != NULL) {
		errno = EINVAL;
		return -1;
	}

	if(value == NULL) value = "";

	namelen = strlen(name);
	vallen	= strlen(value);

	/* Replace in place if the variable already exists. */
	if(environ != NULL) {
		for(i = 0; environ[i] != NULL; i++) {
			if(strncmp(environ[i], name, namelen) == 0 && environ[i][namelen] == '=') {
				if(!overwrite) return 0;

				entry = malloc(namelen + 1 + vallen + 1);
				if(entry == NULL) {
					errno = ENOMEM;
					return -1;
				}
				memcpy(entry, name, namelen);
				entry[namelen] = '=';
				strcpy(entry + namelen + 1, value);

				environ[i] = entry;
				return 0;
			}
		}
	}

	entry = malloc(namelen + 1 + vallen + 1);
	if(entry == NULL) {
		errno = ENOMEM;
		return -1;
	}
	memcpy(entry, name, namelen);
	entry[namelen] = '=';
	strcpy(entry + namelen + 1, value);

	n = 0;
	if(environ != NULL) {
		while(environ[n] != NULL) n++;
	}

	if(environ == NULL || !environ_malloced) {
		newenv = malloc((n + 2) * sizeof(char*));
		if(newenv == NULL) {
			free(entry);
			errno = ENOMEM;
			return -1;
		}
		for(i = 0; i < n; i++) newenv[i] = environ[i];
		newenv[n]	 = entry;
		newenv[n + 1]	 = NULL;
		environ		 = newenv;
		environ_malloced = 1;
	} else {
		newenv = realloc(environ, (n + 2) * sizeof(char*));
		if(newenv == NULL) {
			free(entry);
			errno = ENOMEM;
			return -1;
		}
		environ	       = newenv;
		environ[n]     = entry;
		environ[n + 1] = NULL;
	}

	return 0;
}
