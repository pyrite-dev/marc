#include <errno.h>
#include <limits.h>
#include <unistd.h>

long pathconf(const char* path, int name) {
	(void)path;

	switch(name) {
	case _PC_LINK_MAX:
		return 8;
	case _PC_MAX_CANON:
	case _PC_MAX_INPUT:
		return 255;
	case _PC_NAME_MAX:
		return 255;
	case _PC_PATH_MAX:
		return PATH_MAX;
	case _PC_PIPE_BUF:
		return 4096;
	case _PC_CHOWN_RESTRICTED:
	case _PC_NO_TRUNC:
	case _PC_VDISABLE:
		return 1;
	}

	errno = EINVAL;
	return -1;
}

long fpathconf(int fd, int name) {
	(void)fd;
	return pathconf(NULL, name);
}

long sysconf(int name) {
	switch(name) {
	case _SC_ARG_MAX:
		return 65536;
	case _SC_CLK_TCK:
		return 100;
	case _SC_NGROUPS_MAX:
		return 16;
	case _SC_OPEN_MAX:
		return 64;
	case _SC_PAGESIZE:
		return 4096;
	case _SC_NPROCESSORS_CONF:
	case _SC_NPROCESSORS_ONLN:
		return 1;
	}

	errno = EINVAL;
	return -1;
}

int getpagesize(void) {
	return 4096;
}
