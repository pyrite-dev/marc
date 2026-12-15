#ifndef __NETINET_IP_H__
#define __NETINET_IP_H__

#include <sys/types.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>

#define IPVERSION 4

struct ip {
#ifdef __LITTLE_ENDIAN__
	u_char ip_hl:4;
	u_char ip_v:4;
#else
	u_char ip_v:4;
	u_char ip_hl:4;
#endif
	u_char	 ip_tos;
	short	 ip_len;
	u_short	 ip_id;
	short	 ip_off;
#define IP_DF	  0x4000
#define IP_MF	  0x2000
#define IP_OFFMASK 0x1fff
	u_char	 ip_ttl;
	u_char	 ip_p;
	u_short	 ip_sum;
	struct in_addr ip_src, ip_dst;
};

#define IP_MAXPACKET 65535
#define MAX_IPOPTLEN 40

#define IPTOS_LOWDELAY	   0x10
#define IPTOS_THROUGHPUT   0x08
#define IPTOS_RELIABILITY  0x04

#define IPOPT_COPIED(o)	 ((o) & 0x80)
#define IPOPT_CLASS(o)	 ((o) & 0x60)
#define IPOPT_NUMBER(o)	 ((o) & 0x1f)

#define IPOPT_CONTROL	0x00
#define IPOPT_RESERVED1 0x20
#define IPOPT_DEBMEAS	0x40
#define IPOPT_RESERVED2 0x60

#define IPOPT_EOL   0
#define IPOPT_NOP   1
#define IPOPT_RR    7
#define IPOPT_TS    68
#define IPOPT_SECURITY 130
#define IPOPT_LSRR  131
#define IPOPT_SATID 136
#define IPOPT_SSRR  137

#define IPOPT_OPTVAL 0
#define IPOPT_OLEN   1
#define IPOPT_OFFSET 2
#define IPOPT_MINOFF 4

#define MAXTTL	 255
#define IPDEFTTL 64
#define IP_MSS	 576

#endif
