#ifndef __NETINET_IP_H__
#define __NETINET_IP_H__

#include <sys/types.h>
#include <netinet/in.h>

#define IPVERSION    4
#define IP_HDR_LEN   20 /* wire length; sizeof(struct ip) may pad */
#define IPDEFTTL     64
#define IP_MAXPACKET 65535

struct ip {
	unsigned char  ip_vhl;
	unsigned char  ip_tos;
	unsigned short ip_len; /* network order on wire */
	unsigned short ip_id;
	unsigned short ip_off;
	unsigned char  ip_ttl;
	unsigned char  ip_p;
	unsigned short ip_sum;
	struct in_addr ip_src;
	struct in_addr ip_dst;
};

#define IP_V(ip)   ((ip)->ip_vhl >> 4)
#define IP_HL(ip)  ((ip)->ip_vhl & 0x0f)
#define IP_DF	   0x4000
#define IP_MF	   0x2000
#define IP_OFFMASK 0x1fff

#endif
