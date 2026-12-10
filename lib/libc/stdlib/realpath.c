#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>
#include <errno.h>

char* realpath(const char* path, char* resolved) {
	char   buf[PATH_MAX];
	char   res[PATH_MAX];
	size_t len, n, i, start;
	char*  out;

	if(path == NULL || *path == '\0') {
		errno = ENOENT;
		return NULL;
	}

	if(*path == '/') {
		len = strlen(path);
		if(len >= sizeof(buf)) {
			errno = ENAMETOOLONG;
			return NULL;
		}
		strcpy(buf, path);
	} else {
		if(getcwd(buf, sizeof(buf)) == NULL) return NULL;
		len = strlen(buf);
		if(len + 1 + strlen(path) >= sizeof(buf)) {
			errno = ENAMETOOLONG;
			return NULL;
		}
		buf[len++] = '/';
		strcpy(buf + len, path);
	}

	n = 0;
	i = 0;
	while(buf[i] != '\0') {
		while(buf[i] == '/') i++;
		if(buf[i] == '\0') break;
		start = i;
		while(buf[i] != '\0' && buf[i] != '/') i++;
		len = i - start;
		if(len == 1 && buf[start] == '.') continue;
		if(len == 2 && buf[start] == '.' && buf[start + 1] == '.') {
			while(n > 0 && res[n - 1] != '/') n--;
			if(n > 0) n--;
			continue;
		}
		if(n + 1 + len >= sizeof(res)) {
			errno = ENAMETOOLONG;
			return NULL;
		}
		res[n++] = '/';
		while(start < i) res[n++] = buf[start++];
	}
	if(n == 0) res[n++] = '/';
	res[n] = '\0';

	if(resolved == NULL) {
		out = malloc(n + 1);
		if(out == NULL) return NULL;
	} else {
		out = resolved;
	}
	strcpy(out, res);
	return out;
}
