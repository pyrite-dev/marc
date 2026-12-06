#ifndef __TERMIOS_H__
#define __TERMIOS_H__

#include <sys/termios.h>

int	tcgetattr(int fd, struct termios* tp);
int	tcsetattr(int fd, int action, const struct termios* tp);
speed_t cfgetispeed(const struct termios* tp);
speed_t cfgetospeed(const struct termios* tp);

#endif
