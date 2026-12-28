#include <poll.h>
#include <errno.h>
#include <stddef.h>

#include <sys/syscall.h>
#include <sys/time.h>

int ppoll(struct pollfd* fds, nfds_t nfds, const struct timespec* timeout, const sigset_t* sigmask) {
	int r = _syscall(SYS_ppoll, (reg_t)fds, (reg_t)nfds, (reg_t)timeout, (reg_t)sigmask);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}

int poll(struct pollfd* fds, nfds_t nfds, int timeout) {
	struct timespec ts;

	if(timeout < 0) return ppoll(fds, nfds, NULL, NULL);

	ts.tv_sec  = timeout / 1000;
	ts.tv_nsec = (long)(timeout % 1000) * 1000000L;

	return ppoll(fds, nfds, &ts, NULL);
}
