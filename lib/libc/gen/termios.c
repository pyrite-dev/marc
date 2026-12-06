#include <termios.h>
#include <errno.h>

#include <sys/ioctl.h>

int tcgetattr(int fd, struct termios* tp) {
	return ioctl(fd, TIOCGETA, tp);
}

int tcsetattr(int fd, int action, const struct termios* tp) {
	unsigned long cmd;

	action &= ~TCSASOFT;

	switch(action) {
	case TCSANOW:
		cmd = TIOCSETA;
		break;
	case TCSADRAIN:
		cmd = TIOCSETAW;
		break;
	case TCSAFLUSH:
		cmd = TIOCSETAF;
		break;
	default:
		errno = EINVAL;
		return -1;
	}

	return ioctl(fd, cmd, tp);
}

speed_t cfgetispeed(const struct termios* tp) {
	return tp->c_ispeed;
}

speed_t cfgetospeed(const struct termios* tp) {
	return tp->c_ospeed;
}
