#ifndef __TERMIOS_H__
#define __TERMIOS_H__

#include <sys/termios.h>
#include <sys/types.h>

int	tcgetattr(int fd, struct termios* tp);
int	tcsetattr(int fd, int action, const struct termios* tp);
pid_t	tcgetpgrp(int fd);
int	tcsetpgrp(int fd, pid_t pgrp);
speed_t cfgetispeed(const struct termios* tp);
speed_t cfgetospeed(const struct termios* tp);
int	cfsetispeed(struct termios* tp, speed_t speed);
int	cfsetospeed(struct termios* tp, speed_t speed);
int	cfsetspeed(struct termios* tp, speed_t speed);
void	cfmakeraw(struct termios* tp);
int	tcflush(int fd, int queue);
int	tcdrain(int fd);
int	tcflow(int fd, int action);
int	tcsendbreak(int fd, int duration);

#endif
