#ifndef __SYS_SOCKET_H__
#define __SYS_SOCKET_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#include <stddef.h>

#define AF_UNSPEC 0
#define AF_UNIX	  1
#define AF_LOCAL  AF_UNIX
#define AF_INET	  2
#define AF_MAX	  3

#define SOCK_STREAM 1
#define SOCK_DGRAM  2

#define SHUT_RD	  0
#define SHUT_WR	  1
#define SHUT_RDWR 2

#define SOMAXCONN 8

typedef unsigned int socklen_t;
typedef unsigned char sa_family_t;

struct sockaddr {
	unsigned char sa_len;
	sa_family_t   sa_family;
	char	      sa_data[14];
};

struct uio;
struct selinfo;
struct socket;

__BEGIN_EXTERN_C__

int	socket(int domain, int type, int protocol);
int	bind(int fd, const struct sockaddr* addr, socklen_t len);
int	listen(int fd, int backlog);
int	accept(int fd, struct sockaddr* addr, socklen_t* len);
int	connect(int fd, const struct sockaddr* addr, socklen_t len);
int	socketpair(int domain, int type, int protocol, int sv[2]);
int	shutdown(int fd, int how);
int	getsockname(int fd, struct sockaddr* addr, socklen_t* len);
int	getpeername(int fd, struct sockaddr* addr, socklen_t* len);
ssize_t send(int fd, const void* buf, size_t len, int flags);
ssize_t recv(int fd, void* buf, size_t len, int flags);

#ifdef __KERNEL__
struct sockops {
	int (*attach)(struct socket* so, int type, int protocol);
	int (*bind)(struct socket* so, const struct sockaddr* addr, int len);
	int (*listen)(struct socket* so, int backlog);
	int (*accept)(struct socket* so, struct socket** result, int nonblock);
	int (*connect)(struct socket* so, const struct sockaddr* addr, int len);
	int (*socketpair)(struct socket* so1, struct socket* so2);
	int (*send)(struct socket* so, struct uio* uio, int nonblock);
	int (*recv)(struct socket* so, struct uio* uio, int nonblock);
	int (*shutdown)(struct socket* so, int how);
	void (*detach)(struct socket* so);
	int (*poll)(struct socket* so, int events);
	struct selinfo* (*selinfo)(struct socket* so, int write);
	int (*sockname)(struct socket* so, struct sockaddr* addr, int* len, int peer);
	int (*size)(struct socket* so);
};

struct socket {
	const struct sockops* ops;
	int		      domain;
	int		      type;
	unsigned int	      ref;
	void*		      data;
};

int  socket_create(int domain, int type, int protocol, struct socket** result);
void socket_ref(struct socket* so);
void socket_close(struct socket* so);
int  socket_unlink_path(const char* path);
#endif

__END_EXTERN_C__

#endif
