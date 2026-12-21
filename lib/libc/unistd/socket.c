#include <errno.h>
#include <fcntl.h>

#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/types.h>

static int sockret(int r) {
	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}

int socket(int domain, int type, int protocol) {
	int flags = 0;
	int fd;

	if(type & SOCK_NONBLOCK) flags |= O_NONBLOCK;
	if(type & SOCK_CLOEXEC) flags |= FD_CLOEXEC;
	type &= ~(SOCK_NONBLOCK | SOCK_CLOEXEC);

	fd = sockret(_syscall(SYS_socket, domain, type, protocol, 0, 0));
	if(fd < 0) return fd;

	if(flags & O_NONBLOCK) {
		int fl = fcntl(fd, F_GETFL, 0);
		if(fl >= 0) fcntl(fd, F_SETFL, fl | O_NONBLOCK);
	}
	if(flags & FD_CLOEXEC) fcntl(fd, F_SETFD, FD_CLOEXEC);

	return fd;
}

int bind(int fd, const struct sockaddr* addr, socklen_t len) {
	return sockret(_syscall(SYS_bind, fd, (reg_t)addr, (reg_t)len, 0, 0));
}

int listen(int fd, int backlog) {
	return sockret(_syscall(SYS_listen, fd, backlog, 0, 0, 0));
}

int accept(int fd, struct sockaddr* addr, socklen_t* len) {
	return sockret(_syscall(SYS_accept, fd, (reg_t)addr, (reg_t)len, 0, 0));
}

int connect(int fd, const struct sockaddr* addr, socklen_t len) {
	return sockret(_syscall(SYS_connect, fd, (reg_t)addr, (reg_t)len, 0, 0));
}

int socketpair(int domain, int type, int protocol, int sv[2]) {
	return sockret(_syscall(SYS_socketpair, domain, type, protocol, (reg_t)sv, 0));
}

int shutdown(int fd, int how) {
	return sockret(_syscall(SYS_shutdown, fd, how, 0, 0, 0));
}

int getsockname(int fd, struct sockaddr* addr, socklen_t* len) {
	return sockret(_syscall(SYS_getsockname, fd, (reg_t)addr, (reg_t)len, 0, 0));
}

int getpeername(int fd, struct sockaddr* addr, socklen_t* len) {
	return sockret(_syscall(SYS_getpeername, fd, (reg_t)addr, (reg_t)len, 0, 0));
}

ssize_t send(int fd, const void* buf, size_t len, int flags) {
	return sockret(_syscall(SYS_send, fd, (reg_t)buf, (reg_t)len, flags, 0));
}

ssize_t recv(int fd, void* buf, size_t len, int flags) {
	return sockret(_syscall(SYS_recv, fd, (reg_t)buf, (reg_t)len, flags, 0));
}

ssize_t sendmsg(int fd, const struct msghdr* msg, int flags) {
	return sockret(_syscall(SYS_sendmsg, fd, (reg_t)msg, flags, 0, 0));
}

ssize_t recvmsg(int fd, struct msghdr* msg, int flags) {
	return sockret(_syscall(SYS_recvmsg, fd, (reg_t)msg, flags, 0, 0));
}

ssize_t sendto(int fd, const void* buf, size_t len, int flags, const struct sockaddr* addr, socklen_t addrlen) {
	return sockret(_syscall(SYS_sendto, fd, (reg_t)buf, (reg_t)len, flags, (reg_t)addr, (reg_t)addrlen));
}

ssize_t recvfrom(int fd, void* buf, size_t len, int flags, struct sockaddr* addr, socklen_t* addrlen) {
	return sockret(_syscall(SYS_recvfrom, fd, (reg_t)buf, (reg_t)len, flags, (reg_t)addr, (reg_t)addrlen));
}

int setsockopt(int fd, int level, int optname, const void* optval, socklen_t optlen) {
	return sockret(_syscall(SYS_setsockopt, fd, level, optname, (reg_t)optval, (reg_t)optlen));
}

int getsockopt(int fd, int level, int optname, void* optval, socklen_t* optlen) {
	return sockret(_syscall(SYS_getsockopt, fd, level, optname, (reg_t)optval, (reg_t)optlen));
}
