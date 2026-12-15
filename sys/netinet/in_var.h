#ifndef __NETINET_IN_VAR_H__
#define __NETINET_IN_VAR_H__

#include <sys/types.h>
#include <net/if.h>
#include <netinet/in.h>

struct in_ifaddr {
	struct in_ifaddr* ia_next;
	struct ifnet*	  ia_ifp;
	u_int32_t	  ia_addr;   /* host byte order */
	u_int32_t	  ia_mask;   /* host byte order */
	u_int32_t	  ia_broadaddr;
	struct ifaddr	  ia_ifa;    /* if_addrlist node */
	struct sockaddr_in ia_sin;
	struct sockaddr_in ia_sinmask;
	struct sockaddr_in ia_sinbcast;
};

#ifdef __KERNEL__
extern struct in_ifaddr* in_ifaddr;

struct in_ifaddr* in_ifaddr_of(struct ifnet* ifp);
struct in_ifaddr* in_localaddr(u_int32_t addr); /* host order */
int		  in_setaddr(struct ifnet* ifp, u_int32_t addr, u_int32_t mask);
u_int32_t	  in_selectsrc(u_int32_t dst); /* host order, 0 if none */
int		  in_broadcast(u_int32_t addr);
#endif

#endif
