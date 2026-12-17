#include <dirent.h>
#include <errno.h>
#include <stdlib.h>

#include "_dirent.h"

DIR* fdopendir(int fd) {
	DIR* dir;

	if(fd < 0) {
		errno = EBADF;
		return NULL;
	}

	dir = malloc(sizeof(*dir));
	if(dir == NULL) {
		errno = ENOMEM;
		return NULL;
	}

	dir->fd	   = fd;
	dir->count = 0;
	dir->pos   = 0;

	return dir;
}
