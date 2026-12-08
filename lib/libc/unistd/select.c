#include <sys/select.h>
#include <errno.h>

#include <sys/syscall.h>

int select(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, struct timeval* timeout) {
	int r = _syscall(SYS_select, (reg_t)nfds, (reg_t)readfds, (reg_t)writefds, (reg_t)exceptfds, (reg_t)timeout);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
