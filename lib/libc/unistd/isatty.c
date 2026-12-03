#include <unistd.h>

#include <sys/ioctl.h>
#include <sys/termios.h>

int isatty(int fd) {
	struct termios t;

	return ioctl(fd, TIOCGETA, &t) == 0;
}
