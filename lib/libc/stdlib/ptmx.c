#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>

int posix_openpt(int flags) {
	if((flags & 3) != O_RDWR || (flags & ~(O_RDWR | O_NOCTTY | O_CLOEXEC)) != 0) {
		errno = EINVAL;
		return -1;
	}

	return open("/dev/ptmx", flags);
}

int ptsname_r(int fd, char* buf, size_t size) {
	unsigned int minor;
	char	     name[32];

	if(ioctl(fd, TIOCGPTN, &minor) != 0) return errno;

	snprintf(name, sizeof(name), "/dev/pts/%u", minor);

	if(strlen(name) + 1 > size) return ERANGE;

	strcpy(buf, name);

	return 0;
}

char* ptsname(int fd) {
	static char buf[32];
	int	    error;

	error = ptsname_r(fd, buf, sizeof(buf));
	if(error != 0) {
		errno = error;
		return NULL;
	}

	return buf;
}

int grantpt(int fd) {
	return ioctl(fd, TIOCGRANTPT, (char*)NULL);
}

int unlockpt(int fd) {
	int locked = 0;

	return ioctl(fd, TIOCSPTLCK, &locked);
}
