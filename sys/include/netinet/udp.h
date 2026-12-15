#ifndef __NETINET_UDP_H__
#define __NETINET_UDP_H__

struct udphdr {
	unsigned short uh_sport;
	unsigned short uh_dport;
	unsigned short uh_ulen;
	unsigned short uh_sum;
};

#endif
