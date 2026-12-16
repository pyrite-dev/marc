#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <string.h>

char* getwd(char* buf) {
	if(getcwd(buf, PATH_MAX) == NULL) {
		strcpy(buf, strerror(errno));
		return NULL;
	}
	return buf;
}
