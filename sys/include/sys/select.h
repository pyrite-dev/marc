#ifndef __SYS_SELECT_H__
#define __SYS_SELECT_H__

#include <sys/cdefs.h>

#define FD_SETSIZE 32

typedef struct fd_set {
	unsigned int fds_bits[1];
} fd_set;

#define FD_SET(fd, set)	  ((set)->fds_bits[0] |= (1U << (fd)))
#define FD_CLR(fd, set)	  ((set)->fds_bits[0] &= ~(1U << (fd)))
#define FD_ISSET(fd, set) (((set)->fds_bits[0] & (1U << (fd))) != 0)
#define FD_ZERO(set)	  ((set)->fds_bits[0] = 0)

struct timeval;

__BEGIN_EXTERN_C__

int select(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, struct timeval* timeout);

#ifdef __KERNEL__
#define SEL_READ  0x01
#define SEL_WRITE 0x02

struct proc;

struct selinfo {
	struct proc* proc;
};

void selrecord(struct selinfo* si, struct proc* proc);
void selwakeup(struct selinfo* si);

void select_init(void);

int sys_select(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, struct timeval* timeout);
#endif

__END_EXTERN_C__

#endif
