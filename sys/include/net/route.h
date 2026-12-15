#ifndef __NET_ROUTE_H__
#define __NET_ROUTE_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/socket.h>

struct rt_metrics {
	u_long rmx_locks;
	u_long rmx_mtu;
	u_long rmx_hopcount;
	u_long rmx_expire;
	u_long rmx_recvpipe;
	u_long rmx_sendpipe;
	u_long rmx_ssthresh;
	u_long rmx_rtt;
	u_long rmx_rttvar;
	u_long rmx_pksent;
};

struct ortentry {
	u_long	       rt_hash;
	struct sockaddr rt_dst;
	struct sockaddr rt_gateway;
	short	       rt_flags;
	short	       rt_refcnt;
	u_long	       rt_use;
	caddr_t	       rt_ifp;
};

#define RTF_UP		0x1
#define RTF_GATEWAY	0x2
#define RTF_HOST	0x4
#define RTF_REJECT	0x8
#define RTF_DYNAMIC	0x10
#define RTF_MODIFIED	0x20
#define RTF_DONE	0x40
#define RTF_MASK	0x80
#define RTF_CLONING	0x100
#define RTF_XRESOLVE	0x200
#define RTF_LLINFO	0x400
#define RTF_STATIC	0x800
#define RTF_BLACKHOLE	0x1000
#define RTF_PROTO2	0x4000
#define RTF_PROTO1	0x8000

struct rt_msghdr {
	u_short	       rtm_msglen;
	u_char	       rtm_version;
	u_char	       rtm_type;
	u_short	       rtm_index;
	int	       rtm_flags;
	int	       rtm_addrs;
	pid_t	       rtm_pid;
	int	       rtm_seq;
	int	       rtm_errno;
	int	       rtm_use;
	u_long	       rtm_inits;
	struct rt_metrics rtm_rmx;
};

#define RTM_VERSION 3

#define RTM_ADD	    0x1
#define RTM_DELETE  0x2
#define RTM_CHANGE  0x3
#define RTM_GET	    0x4
#define RTM_LOSING  0x5
#define RTM_REDIRECT 0x6
#define RTM_MISS    0x7
#define RTM_LOCK    0x8
#define RTM_OLDADD  0x9
#define RTM_OLDDEL  0xa
#define RTM_RESOLVE 0xb
#define RTM_NEWADDR 0xc
#define RTM_DELADDR 0xd
#define RTM_IFINFO  0xe

#define RTA_DST	     0x1
#define RTA_GATEWAY  0x2
#define RTA_NETMASK  0x4
#define RTA_GENMASK  0x8
#define RTA_IFP	     0x10
#define RTA_IFA	     0x20
#define RTA_AUTHOR   0x40
#define RTA_BRD	     0x80

#define RTAX_DST     0
#define RTAX_GATEWAY 1
#define RTAX_NETMASK 2
#define RTAX_GENMASK 3
#define RTAX_IFP     4
#define RTAX_IFA     5
#define RTAX_AUTHOR  6
#define RTAX_BRD     7
#define RTAX_MAX     8

#endif
