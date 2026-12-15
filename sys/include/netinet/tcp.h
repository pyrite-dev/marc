#ifndef __NETINET_TCP_H__
#define __NETINET_TCP_H__

struct tcphdr {
	unsigned short th_sport;
	unsigned short th_dport;
	unsigned int   th_seq;
	unsigned int   th_ack;
	unsigned char  th_offx2;
	unsigned char  th_flags;
	unsigned short th_win;
	unsigned short th_sum;
	unsigned short th_urp;
};

#define TCP_HDR_LEN 20 /* wire length; sizeof may pad */

#define TH_FIN	   0x01
#define TH_SYN	   0x02
#define TH_RST	   0x04
#define TH_PUSH	   0x08
#define TH_ACK	   0x10
#define TH_URG	   0x20
#define TH_OFF(th) ((th)->th_offx2 >> 4)

#define TCP_NODELAY 1
#define TCP_MAXSEG  2

#endif
