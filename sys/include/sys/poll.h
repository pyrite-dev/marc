#ifndef __SYS_POLL_H__
#define __SYS_POLL_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/signal.h>

#define POLLIN	   0x0001
#define POLLPRI	   0x0002
#define POLLOUT	   0x0004
#define POLLERR	   0x0008
#define POLLHUP	   0x0010
#define POLLNVAL   0x0020
#define POLLRDNORM 0x0040
#define POLLRDBAND 0x0080
#define POLLWRNORM 0x0100
#define POLLWRBAND 0x0200

struct pollfd {
	int   fd;
	short events;
	short revents;
};

typedef unsigned int nfds_t;

struct timespec;

__BEGIN_EXTERN_C__

int poll(struct pollfd* fds, nfds_t nfds, int timeout);
int ppoll(struct pollfd* fds, nfds_t nfds, const struct timespec* timeout, const sigset_t* sigmask);

#ifdef __KERNEL__
int sys_ppoll(struct pollfd* fds, nfds_t nfds, const struct timespec* timeout, const sigset_t* sigmask);
#endif

__END_EXTERN_C__

#endif
