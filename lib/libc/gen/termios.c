#include <termios.h>
#include <errno.h>

#include <sys/ioctl.h>
#include <sys/fcntl.h>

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

pid_t tcgetpgrp(int fd) {
	pid_t pgrp;
	int   r;

	r = ioctl(fd, TIOCGPGRP, &pgrp);
	if(r < 0) return -1;

	return pgrp;
}

int tcsetpgrp(int fd, pid_t pgrp) {
	return ioctl(fd, TIOCSPGRP, &pgrp);
}

speed_t cfgetispeed(const struct termios* tp) {
	return tp->c_ispeed;
}

speed_t cfgetospeed(const struct termios* tp) {
	return tp->c_ospeed;
}

int cfsetispeed(struct termios* tp, speed_t speed) {
	tp->c_ispeed = speed;
	return 0;
}

int cfsetospeed(struct termios* tp, speed_t speed) {
	tp->c_ospeed = speed;
	return 0;
}

int cfsetspeed(struct termios* tp, speed_t speed) {
	tp->c_ispeed = speed;
	tp->c_ospeed = speed;
	return 0;
}

void cfmakeraw(struct termios* tp) {
	tp->c_iflag &= ~(IGNBRK | BRKINT | PARMRK | INPCK | ISTRIP | INLCR | IGNCR |
			 ICRNL | IXON);
	tp->c_oflag &= ~OPOST;
	tp->c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
	tp->c_cflag &= ~(CSIZE | PARENB);
	tp->c_cflag |= CS8;
	tp->c_cc[VMIN]	= 1;
	tp->c_cc[VTIME] = 0;
}

int tcflush(int fd, int queue) {
	int rw;

	switch(queue) {
	case TCIFLUSH:
		rw = FREAD;
		break;
	case TCOFLUSH:
		rw = FWRITE;
		break;
	case TCIOFLUSH:
		rw = 0;
		break;
	default:
		errno = EINVAL;
		return -1;
	}

	return ioctl(fd, TIOCFLUSH, &rw);
}

int tcdrain(int fd) {
	struct termios tp;

	if(tcgetattr(fd, &tp) < 0) return -1;
	return tcsetattr(fd, TCSADRAIN, &tp);
}

int tcflow(int fd, int action) {
	switch(action) {
	case TCOOFF:
		return ioctl(fd, TIOCSTOP, 0);
	case TCOON:
		return ioctl(fd, TIOCSTART, 0);
	case TCIOFF:
	case TCION:
		/* no input flow control to toggle */
		return 0;
	default:
		errno = EINVAL;
		return -1;
	}
}

int tcsendbreak(int fd, int duration) {
	(void)duration;
	/* no break generation in the serial drivers yet */
	return tcdrain(fd);
}
