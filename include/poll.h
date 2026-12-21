#ifndef __POLL_H__
#define __POLL_H__

#include <sys/cdefs.h>
#include <sys/types.h>

typedef unsigned int nfds_t;

struct pollfd {
	int   fd;
	short events;
	short revents;
};

#define POLLIN	  0x001
#define POLLPRI	  0x002
#define POLLOUT	  0x004
#define POLLERR	  0x008
#define POLLHUP	  0x010
#define POLLNVAL  0x020
#define POLLRDNORM 0x040
#define POLLWRNORM 0x100

__BEGIN_EXTERN_C__
int poll(struct pollfd* fds, nfds_t nfds, int timeout);
__END_EXTERN_C__

#endif
