#ifndef __SYS_SOCKET_H__
#define __SYS_SOCKET_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/uio.h>

#include <stddef.h>

#define AF_UNSPEC 0
#define AF_UNIX	  1
#define AF_LOCAL  AF_UNIX
#define AF_INET	  2
#define AF_ROUTE  17
#define AF_LINK	  18
#define AF_MAX	  19

#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define SOCK_RAW    3

#define SHUT_RD	  0
#define SHUT_WR	  1
#define SHUT_RDWR 2

#define SOMAXCONN 8

#define SOL_SOCKET   0xffff
#define SO_DEBUG     0x0001
#define SO_REUSEADDR 0x0004
#define SO_KEEPALIVE 0x0008
#define SO_DONTROUTE 0x0010
#define SO_BROADCAST 0x0020
#define SO_LINGER    0x0080
#define SO_SNDBUF    0x1001
#define SO_RCVBUF    0x1002
#define SO_ERROR     0x1007
#define SO_RCVLOWAT  0x1004
#define SO_SNDLOWAT  0x1003
#define SO_RCVTIMEO  0x1006
#define SO_SNDTIMEO  0x1005

#define MSG_OOB	      0x01
#define MSG_PEEK      0x02
#define MSG_DONTROUTE 0x04
#define MSG_EOR	      0x08
#define MSG_TRUNC     0x10
#define MSG_CTRUNC    0x20
#define MSG_WAITALL   0x40
#define MSG_DONTWAIT  0x80

typedef unsigned int  socklen_t;
typedef unsigned char sa_family_t;

struct sockaddr {
	unsigned char sa_len;
	sa_family_t   sa_family;
	char	      sa_data[14];
};

struct selinfo;

struct linger {
	int l_onoff;
	int l_linger;
};

struct msghdr {
	void*	      msg_name;
	socklen_t     msg_namelen;
	struct iovec* msg_iov;
	int	      msg_iovlen;
	void*	      msg_control;
	socklen_t     msg_controllen;
	int	      msg_flags;
};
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
ssize_t sendto(int fd, const void* buf, size_t len, int flags, const struct sockaddr* addr, socklen_t addrlen);
ssize_t recvfrom(int fd, void* buf, size_t len, int flags, struct sockaddr* addr, socklen_t* addrlen);
ssize_t sendmsg(int fd, const struct msghdr* msg, int flags);
ssize_t recvmsg(int fd, struct msghdr* msg, int flags);
int	setsockopt(int fd, int level, int optname, const void* optval, socklen_t optlen);
int	getsockopt(int fd, int level, int optname, void* optval, socklen_t* optlen);

#ifdef __KERNEL__
struct sockops {
	int (*attach)(struct socket* so, int type, int protocol);
	int (*bind)(struct socket* so, const struct sockaddr* addr, int len);
	int (*listen)(struct socket* so, int backlog);
	int (*accept)(struct socket* so, struct socket** result, int nonblock);
	int (*connect)(struct socket* so, const struct sockaddr* addr, int len);
	int (*socketpair)(struct socket* so1, struct socket* so2);
	int (*send)(struct socket* so, struct uio* uio, int nonblock, int flags, const struct sockaddr* addr, int addrlen);
	int (*recv)(struct socket* so, struct uio* uio, int nonblock, int flags, struct sockaddr* addr, int* addrlen, int* msgflags);
	int (*shutdown)(struct socket* so, int how);
	void (*detach)(struct socket* so);
	int (*poll)(struct socket* so, int events);
	struct selinfo* (*selinfo)(struct socket* so, int write);
	int (*sockname)(struct socket* so, struct sockaddr* addr, int* len, int peer);
	int (*size)(struct socket* so);
	int (*setsockopt)(struct socket* so, int level, int optname, const void* optval, int optlen);
	int (*getsockopt)(struct socket* so, int level, int optname, void* optval, int* optlen);
	int (*ioctl)(struct socket* so, unsigned long cmd, void* data, int flags);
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
int  sys_setsockopt(int fd, int level, int optname, const void* optval, int optlen);
int  sys_getsockopt(int fd, int level, int optname, void* optval, int* optlen);

extern const struct sockops inet_ops;
#endif

__END_EXTERN_C__

#endif
