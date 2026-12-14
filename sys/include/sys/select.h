#ifndef __SYS_SELECT_H__
#define __SYS_SELECT_H__

#include <sys/cdefs.h>

#define FD_SETSIZE 128

typedef struct fd_set {
	unsigned int fds_bits[FD_SETSIZE / 32];
} fd_set;

#define FD_SET(fd, set)   ((set)->fds_bits[(fd) / 32] |= (1U << ((fd) % 32)))
#define FD_CLR(fd, set)   ((set)->fds_bits[(fd) / 32] &= ~(1U << ((fd) % 32)))
#define FD_ISSET(fd, set) (((set)->fds_bits[(fd) / 32] & (1U << ((fd) % 32))) != 0)
#define FD_ZERO(set)                                                              \
	do {                                                                      \
		unsigned int _i;                                                  \
		for(_i = 0; _i < FD_SETSIZE / 32; _i++) (set)->fds_bits[_i] = 0; \
	} while(0)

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
