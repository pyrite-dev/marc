#ifndef __NET_ROUTE_H__
#define __NET_ROUTE_H__

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>

/* rt_flags */
#define RTF_UP	    0x1 /* route usable */
#define RTF_GATEWAY 0x2 /* destination is a gateway */
#define RTF_HOST    0x4 /* host entry (net otherwise) */
#define RTF_LOCAL   0x8 /* local address */

struct rtireq {
	struct sockaddr rt_dst;		  /* destination */
	struct sockaddr rt_gateway;	  /* gateway, AF_UNSPEC if direct */
	struct sockaddr rt_netmask;	  /* mask, AF_UNSPEC if host */
	int		rt_flags;	  /* RTF_* */
	int		rt_index;	  /* SIOCGRT: entry index */
	char		rt_dev[IFNAMSIZ]; /* interface, "" if unspecified */
};

#define SIOCADDRT _IOW('i', 23, struct rtireq)
#define SIOCDELRT _IOW('i', 24, struct rtireq)
#define SIOCGRT	  _IOWR('i', 25, struct rtireq) /* by rt_index; ESRCH at end */

#endif
