#ifndef __UTIL_H__
#define __UTIL_H__

#include <sys/cdefs.h>
#include <sys/termios.h>
#include <sys/ioctl.h>

#include <utmp.h>
#include <sys/uio.h>

__BEGIN_EXTERN_C__
void  login(struct utmp* ut);
int   login_tty(int fd);
int   logout(char* line);
void  logwtmp(char* line, char* name, char* host);
int   openpty(int* amaster, int* aslave, char* name, struct termios* termp, struct winsize* winp);
char* ttymsg(struct iovec* iov, int iovcnt, char* line, int timeout);
int   forkpty(int* amaster, char* name, struct termios* termp, struct winsize* winp);
__END_EXTERN_C__

#endif
