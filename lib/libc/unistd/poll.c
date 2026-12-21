#include <poll.h>
#include <sys/select.h>
#include <sys/time.h>
#include <stddef.h>
#include <errno.h>
#include <limits.h>

int poll(struct pollfd* fds, nfds_t nfds, int timeout) {
	fd_set readfds, writefds;
	struct timeval tv;
	struct timeval* tvp = NULL;
	nfds_t i;
	int maxfd = -1;
	int r;

	if(nfds > (nfds_t)FD_SETSIZE) {
		errno = EINVAL;
		return -1;
	}

	FD_ZERO(&readfds);
	FD_ZERO(&writefds);

	for(i = 0; i < nfds; i++) {
		fds[i].revents = 0;
		if(fds[i].fd < 0) continue;
		if(fds[i].fd >= FD_SETSIZE) {
			fds[i].revents = POLLNVAL;
			continue;
		}
		if(fds[i].events & (POLLIN | POLLRDNORM)) FD_SET(fds[i].fd, &readfds);
		if(fds[i].events & (POLLOUT | POLLWRNORM)) FD_SET(fds[i].fd, &writefds);
		if(fds[i].fd > maxfd) maxfd = fds[i].fd;
	}

	if(timeout >= 0) {
		tv.tv_sec = timeout / 1000;
		tv.tv_usec = (timeout % 1000) * 1000;
		tvp = &tv;
	}

	r = select(maxfd + 1, &readfds, &writefds, NULL, tvp);
	if(r < 0) return -1;

	if(r == 0) return 0;

	r = 0;
	for(i = 0; i < nfds; i++) {
		if(fds[i].fd < 0) continue;
		if(fds[i].fd >= FD_SETSIZE) continue;
		if(FD_ISSET(fds[i].fd, &readfds)) {
			fds[i].revents |= POLLIN;
			r++;
		}
		if(FD_ISSET(fds[i].fd, &writefds)) {
			fds[i].revents |= POLLOUT;
			r++;
		}
	}

	return r;
}
