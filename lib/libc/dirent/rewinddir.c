#include <dirent.h>
#include <unistd.h>

#include "_dirent.h"

void rewinddir(DIR* dir) {
	if(dir == NULL) return;

	lseek(dir->fd, 0, SEEK_SET);

	dir->count = 0;
	dir->pos   = 0;
}
