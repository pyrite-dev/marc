#ifndef __NETINET_IP_ICMP_H__
#define __NETINET_IP_ICMP_H__

struct icmp {
	unsigned char  icmp_type;
	unsigned char  icmp_code;
	unsigned short icmp_cksum;
	unsigned short icmp_id;
	unsigned short icmp_seq;
};

#define ICMP_ECHOREPLY	  0
#define ICMP_UNREACH	  3
#define ICMP_ECHO	  8
#define ICMP_TIMXCEED	  11
#define ICMP_UNREACH_PORT 3
#define ICMP_MINLEN	  8

#endif
