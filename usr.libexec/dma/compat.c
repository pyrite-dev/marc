#include <string.h>

#include "compat.h"

extern char *__progname;

char *
basename(char *path)
{
	char *p;

	p = strrchr(path, '/');
	return (p != NULL ? p + 1 : path);
}

const char *
getprogname(void)
{
	return (__progname != NULL ? __progname : "dma");
}
