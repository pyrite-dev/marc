#ifndef __NETINET_IN_H__
#define __NETINET_IN_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/socket.h>

#define IPPROTO_IP   0
#define IPPROTO_ICMP 1
#define IPPROTO_TCP  6
#define IPPROTO_UDP  17
#define IPPROTO_RAW  255

#define INADDR_ANY	 0x00000000UL
#define INADDR_BROADCAST 0xffffffffUL
#define INADDR_NONE	 0xffffffffUL
#define INADDR_LOOPBACK	 0x7f000001UL

#define IN_CLASSA(a)	 ((((u_int32_t)(a)) & 0x80000000UL) == 0)
#define IN_CLASSA_NET	 0xff000000UL
#define IN_CLASSA_NSHIFT 24
#define IN_CLASSA_HOST	 0x00ffffffUL
#define IN_CLASSA_MAX	 128

#define IN_CLASSB(a)	 ((((u_int32_t)(a)) & 0xc0000000UL) == 0x80000000UL)
#define IN_CLASSB_NET	 0xffff0000UL
#define IN_CLASSB_NSHIFT 16
#define IN_CLASSB_HOST	 0x0000ffffUL
#define IN_CLASSB_MAX	 65536

#define IN_CLASSC(a)	 ((((u_int32_t)(a)) & 0xe0000000UL) == 0xc0000000UL)
#define IN_CLASSC_NET	 0xffffff00UL
#define IN_CLASSC_NSHIFT 8
#define IN_CLASSC_HOST	 0x000000ffUL

#define IN_CLASSD(a)	 ((((u_int32_t)(a)) & 0xf0000000UL) == 0xe0000000UL)
#define IN_CLASSD_NET	 0xf0000000UL
#define IN_CLASSD_NSHIFT 28
#define IN_CLASSD_HOST	 0x0fffffffUL
#define IN_MULTICAST(a)	 IN_CLASSD(a)

#define IN_LOOPBACKNET	 127

#define IP_OPTIONS	 1
#define IP_HDRINCL	 2
#define IP_TOS		 3
#define IP_TTL		 4

struct in_addr {
	u_int32_t s_addr;
};

struct sockaddr_in {
	u_char	       sin_len;
	u_char	       sin_family;
	u_short	       sin_port;
	struct in_addr sin_addr;
	char	       sin_zero[8];
};

#define IP_MSS 576

__BEGIN_EXTERN_C__

u_int32_t htonl(u_int32_t value);
u_int32_t ntohl(u_int32_t value);
u_int16_t htons(u_int16_t value);
u_int16_t ntohs(u_int16_t value);

__END_EXTERN_C__

#endif
