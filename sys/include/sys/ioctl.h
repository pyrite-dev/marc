#ifndef __SYS_IOCTL_H__
#define __SYS_IOCTL_H__

#define IOC_DIRMASK  0xe0000000UL
#define IOC_DIRSHIFT 29

#define IOC_PLENMASK  0x1fffUL
#define IOC_PLENSHIFT 16

#define IOC_GRPMASK  0xffUL
#define IOC_GRPSHIFT 8

#define IOC_NUMMASK  0xffUL
#define IOC_NUMSHIFT 1

#define IOC_VOID  0x20000000UL
#define IOC_IN	  0x40000000UL /* Userland -> Kernel */
#define IOC_OUT	  0x80000000UL /* Kernel -> Userland */
#define IOC_INOUT (IOC_IN | IOC_OUT)

#define IOC_DIR(cmd)  ((cmd) & IOC_DIRMASK)
#define IOC_PLEN(cmd) (((cmd) >> IOC_PLENSHIFT) & IOC_PLENMASK)
#define IOC_GRP(cmd)  (((cmd) >> IOC_GRPSHIFT) & IOC_GRPMASK)
#define IOC_NUM(cmd)  (((cmd) >> IOC_NUMSHIFT) & IOC_NUMMASK)

#define _IOC(inout, group, num, plen) ((unsigned long)(inout) | (((unsigned long)(plen) & IOC_PLENMASK) << IOC_PLENSHIFT) | (((unsigned long)(group) & IOC_GRPMASK) << IOC_GRPSHIFT) | (((unsigned long)(num) & IOC_NUMMASK) << IOC_NUMSHIFT))

#define _IO(group, num)		_IOC(IOC_VOID, group, num, 0)
#define _IOR(group, num, type)	_IOC(IOC_OUT, group, num, sizeof(type))
#define _IOW(group, num, type)	_IOC(IOC_IN, group, num, sizeof(type))
#define _IOWR(group, num, type) _IOC(IOC_INOUT, group, num, sizeof(type))

#define TIOCGETA _IOR('t', 1, struct termios)

#define DIOCGSIZE   _IOR('d', 1, off_t)
#define DIOCGRO	    _IOR('d', 2, int)
#define TIOCSETA    _IOW('t', 2, struct termios)
#define TIOCSETAW   _IOW('t', 3, struct termios)
#define TIOCSETAF   _IOW('t', 4, struct termios)
#define TIOCGWINSZ  _IOR('t', 5, struct winsize)
#define TIOCSWINSZ  _IOW('t', 6, struct winsize)
#define TIOCSPGRP   _IOW('t', 7, pid_t)
#define TIOCGPGRP   _IOR('t', 8, pid_t)
#define TIOCNOTTY   _IO('t', 9)
#define TIOCSCTTY   _IO('t', 10)
#define TIOCFLUSH   _IOW('t', 11, int)
#define TIOCSTI	    _IOW('t', 12, char)
#define TIOCSTOP    _IO('t', 13)
#define TIOCSTART   _IO('t', 14)
#define TIOCGETD    _IOR('t', 15, int)
#define TIOCSETD    _IOW('t', 16, int)
#define TIOCPKT	    _IOW('t', 17, int)
#define TIOCGPTN    _IOR('t', 18, unsigned int)
#define TIOCSPTLCK  _IOW('t', 19, int)
#define TIOCGPTLCK  _IOR('t', 20, int)
#define TIOCGRANTPT _IO('t', 21)

#define TIOCPKT_DATA	   0x00
#define TIOCPKT_FLUSHREAD  0x01
#define TIOCPKT_FLUSHWRITE 0x02
#define TIOCPKT_STOP	   0x04
#define TIOCPKT_START	   0x08
#define TIOCPKT_NOSTOP	   0x10
#define TIOCPKT_DOSTOP	   0x20
#define TIOCPKT_IOCTL	   0x40

#define FIOCLEX	 _IO('f', 1)
#define FIONCLEX _IO('f', 2)
#define FIONBIO	 _IOW('f', 3, int)
#define FIONREAD _IOR('f', 4, int)

#include <sys/termios.h>
#include <sys/types.h>
#include <sys/cdefs.h>

struct winsize {
	unsigned short ws_row;
	unsigned short ws_col;
	unsigned short ws_xpixel;
	unsigned short ws_ypixel;
};

__BEGIN_EXTERN_C__

int ioctl(int fd, unsigned long cmd, ...);

__END_EXTERN_C__

#endif
