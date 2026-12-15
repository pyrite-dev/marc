#ifndef __NET_IF_H__
#define __NET_IF_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/socket.h>

#define IFNAMSIZ 16

struct ifreq {
	char ifr_name[IFNAMSIZ];
	union {
		struct sockaddr ifru_addr;
		struct sockaddr ifru_dstaddr;
		struct sockaddr ifru_broadaddr;
		short		ifru_flags;
		int		ifru_metric;
		int		ifru_mtu;
		caddr_t		ifru_data;
	} ifr_ifru;
#define ifr_addr      ifr_ifru.ifru_addr
#define ifr_dstaddr   ifr_ifru.ifru_dstaddr
#define ifr_broadaddr ifr_ifru.ifru_broadaddr
#define ifr_flags     ifr_ifru.ifru_flags
#define ifr_metric    ifr_ifru.ifru_metric
#define ifr_mtu	      ifr_ifru.ifru_mtu
#define ifr_data      ifr_ifru.ifru_data
};

struct ifaliasreq {
	char		  ifra_name[IFNAMSIZ];
	struct sockaddr ifra_addr;
	struct sockaddr ifra_broadaddr;
	struct sockaddr ifra_mask;
};

struct ifconf {
	int ifc_len;
	union {
		caddr_t	      ifcu_buf;
		struct ifreq* ifcu_req;
	} ifc_ifcu;
#define ifc_buf ifc_ifcu.ifcu_buf
#define ifc_req ifc_ifcu.ifcu_req
};

#define IFF_UP		0x0001
#define IFF_BROADCAST	0x0002
#define IFF_DEBUG	0x0004
#define IFF_LOOPBACK	0x0008
#define IFF_POINTOPOINT 0x0010
#define IFF_NOTRAILERS	0x0020
#define IFF_RUNNING	0x0040
#define IFF_NOARP	0x0080
#define IFF_PROMISC	0x0100
#define IFF_ALLMULTI	0x0200
#define IFF_OACTIVE	0x0400
#define IFF_SIMPLEX	0x0800
#define IFF_LINK0	0x1000
#define IFF_LINK1	0x2000
#define IFF_LINK2	0x4000
#define IFF_MULTICAST	0x8000

#define IF_TYPE_ETHERNET 6

struct if_data {
	u_char		ifi_type;
	u_char		ifi_addrlen;
	u_char		ifi_hdrlen;
	u_long		ifi_mtu;
	u_long		ifi_metric;
	u_long		ifi_baudrate;
	u_long		ifi_ipackets;
	u_long		ifi_ierrors;
	u_long		ifi_opackets;
	u_long		ifi_oerrors;
	u_long		ifi_collisions;
	u_long		ifi_ibytes;
	u_long		ifi_obytes;
	u_long		ifi_imcasts;
	u_long		ifi_omcasts;
	u_long		ifi_iqdrops;
	u_long		ifi_noproto;
	struct timeval	ifi_lastchange;
};

#endif
