#ifndef __NETINET_IN_PCBREQ_H__
#define __NETINET_IN_PCBREQ_H__

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>

/* SIOCGPCB: enumerate inpcbs of one protocol by index, ESRCH at end.
 * Addresses and ports are host byte order.  inpr_state is the TCP
 * state (TCPS_* values) or -1 for UDP/raw. */
struct inpcbreq {
	int	  inpr_proto; /* IPPROTO_TCP / IPPROTO_UDP / IPPROTO_ICMP */
	int	  inpr_index;
	u_int32_t inpr_laddr;
	u_int32_t inpr_faddr;
	u_short	  inpr_lport;
	u_short	  inpr_fport;
	int	  inpr_state;
	int	  inpr_flags; /* INPR_* */
	int	  inpr_rcvcc; /* bytes in receive queue */
	int	  inpr_sndcc; /* bytes in send queue */
};

#define INPR_LISTENING 0x01
#define INPR_CONNECTED 0x02

#define SIOCGPCB _IOWR('i', 27, struct inpcbreq)

#endif
