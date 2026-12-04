#include <dirent.h>

#include "_dirent.h"

int dirfd(DIR* dir) {
	return dir->fd;
}
