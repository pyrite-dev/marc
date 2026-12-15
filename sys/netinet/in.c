#include <sys/types.h>
#include <sys/errno.h>
#include <sys/socket.h>
#include <net/if.h>
#include <netinet/in.h>
#include "in_var.h"
#include "../net/route.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct in_ifaddr* in_ifaddr;

static void fill_sin(struct sockaddr_in* sin, u_int32_t addr) {
	memset(sin, 0, sizeof(*sin));
	sin->sin_len	     = sizeof(*sin);
	sin->sin_family	     = AF_INET;
	sin->sin_addr.s_addr = htonl(addr);
}

struct in_ifaddr* in_ifaddr_of(struct ifnet* ifp) {
	struct in_ifaddr* ia;

	for(ia = in_ifaddr; ia != NULL; ia = ia->ia_next) {
		if(ia->ia_ifp == ifp) return ia;
	}
	return NULL;
}

struct in_ifaddr* in_localaddr(u_int32_t addr) {
	struct in_ifaddr* ia;

	for(ia = in_ifaddr; ia != NULL; ia = ia->ia_next) {
		if(ia->ia_addr == addr) return ia;
	}
	return NULL;
}

int in_broadcast(u_int32_t addr) {
	struct in_ifaddr* ia;

	if(addr == INADDR_BROADCAST) return 1;
	for(ia = in_ifaddr; ia != NULL; ia = ia->ia_next) {
		if(addr == ia->ia_broadaddr) return 1;
	}
	return 0;
}

int in_setaddr(struct ifnet* ifp, u_int32_t addr, u_int32_t mask) {
	struct in_ifaddr* ia = in_ifaddr_of(ifp);

	if(ia == NULL) {
		ia = malloc(sizeof(*ia));
		if(ia == NULL) return ENOMEM;
		memset(ia, 0, sizeof(*ia));
		ia->ia_ifp	       = ifp;
		ia->ia_next	       = in_ifaddr;
		in_ifaddr	       = ia;
		ia->ia_ifa.ifa_next    = ifp->if_addrlist;
		ifp->if_addrlist       = &ia->ia_ifa;
		ia->ia_ifa.ifa_ifp     = ifp;
		ia->ia_ifa.ifa_addr    = (struct sockaddr*)&ia->ia_sin;
		ia->ia_ifa.ifa_dstaddr = (struct sockaddr*)&ia->ia_sinbcast;
		ia->ia_ifa.ifa_netmask = (struct sockaddr*)&ia->ia_sinmask;
	}
	if(mask == 0) {
		/* classful default, as Lite2 */
		if((addr & 0x80000000) == 0) mask = 0xff000000;
		else if((addr & 0xc0000000) == 0x80000000)
			mask = 0xffff0000;
		else
			mask = 0xffffff00;
	}
	ia->ia_addr	 = addr;
	ia->ia_mask	 = mask;
	ia->ia_broadaddr = (addr & mask) | ~mask;
	fill_sin(&ia->ia_sin, addr);
	fill_sin(&ia->ia_sinmask, mask);
	fill_sin(&ia->ia_sinbcast, ia->ia_broadaddr);

	rt_delete_if(ifp);
	if(!(ifp->if_flags & IFF_LOOPBACK)) {
		rt_add(addr & mask, mask, 0, ifp, 0);
	}
	return 0;
}

u_int32_t in_selectsrc(u_int32_t dst) {
	struct rtentry* rt;
	u_int32_t	src = 0;

	if(in_localaddr(dst) != NULL) return dst;
	rt = rtalloc(dst);
	if(rt != NULL) {
		struct in_ifaddr* ia = in_ifaddr_of(rt->rt_ifp);
		if(ia != NULL) src = ia->ia_addr;
		rtfree(rt);
	}
	if(src == 0 && in_ifaddr != NULL) src = in_ifaddr->ia_addr;
	return src;
}
