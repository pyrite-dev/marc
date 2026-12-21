#ifndef __NETINET_IN_H__
#define __NETINET_IN_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/endian.h>

#define IPPROTO_IP   0
#define IPPROTO_ICMP 1
#define IPPROTO_TCP  6
#define IPPROTO_UDP  17
#define IPPROTO_RAW  255
#define IPPROTO_IPV6 41

#define INET_ADDRSTRLEN	 16
#define INET6_ADDRSTRLEN 46

#define INADDR_ANY	 0x00000000
#define INADDR_LOOPBACK	 0x7f000001
#define INADDR_BROADCAST 0xffffffff
#define INADDR_NONE	 0xffffffff

typedef u_int32_t      in_addr_t;
typedef unsigned short in_port_t;

struct in_addr {
	u_int32_t s_addr; /* network byte order */
};

struct sockaddr_in {
	unsigned char  sin_len;
	sa_family_t    sin_family;
	unsigned short sin_port; /* network byte order */
	struct in_addr sin_addr;
	char	       sin_zero[8];
};

struct in6_addr {
	unsigned char s6_addr[16];
};

struct sockaddr_in6 {
	unsigned char	sin6_len;
	sa_family_t	sin6_family;
	unsigned short	sin6_port; /* network byte order */
	u_int32_t	sin6_flowinfo;
	struct in6_addr sin6_addr;
	u_int32_t	sin6_scope_id;
};

#define IN6_IS_ADDR_V4MAPPED(a) \
	((a)->s6_addr[0] == 0 && (a)->s6_addr[1] == 0 && \
	 (a)->s6_addr[2] == 0 && (a)->s6_addr[3] == 0 && \
	 (a)->s6_addr[4] == 0 && (a)->s6_addr[5] == 0 && \
	 (a)->s6_addr[6] == 0 && (a)->s6_addr[7] == 0 && \
	 (a)->s6_addr[8] == 0 && (a)->s6_addr[9] == 0 && \
	 (a)->s6_addr[10] == 0xff && (a)->s6_addr[11] == 0xff)

#define htons(x) htobs(x)
#define ntohs(x) btohs(x)
#define htonl(x) htobl(x)
#define ntohl(x) btohl(x)

__BEGIN_EXTERN_C__

char*	    inet_ntoa(struct in_addr in);
u_int32_t   inet_addr(const char* cp);
int	    inet_aton(const char* cp, struct in_addr* inp);
const char* inet_ntop(int af, const void* src, char* dst, socklen_t size);
int	    inet_pton(int af, const char* src, void* dst);

__END_EXTERN_C__

#endif
