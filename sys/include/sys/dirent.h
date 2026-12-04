#ifndef __SYS_DIRENT_H__
#define __SYS_DIRENT_H__

#include <sys/types.h>

#define DIRENT_NAME_MAX 256

struct dirent {
	ino_t d_ino;
	char  d_name[DIRENT_NAME_MAX];
	int   d_namlen;
};

#endif
