#ifndef __NET_ROUTE_H__
#define __NET_ROUTE_H__

#include <sys/types.h>
#include <net/if.h>

#define RTF_UP      0x1
#define RTF_GATEWAY 0x2
#define RTF_HOST    0x4
#define RTF_LOCAL   0x8

struct rtentry {
	struct rtentry* rt_next;
	u_int32_t	rt_dst;	    /* host byte order */
	u_int32_t	rt_mask;    /* host byte order */
	u_int32_t	rt_gateway; /* host byte order, 0 if direct */
	struct ifnet*	rt_ifp;
	int		rt_flags;
	int		rt_refcnt;
};

#ifdef __KERNEL__
struct rtentry* rtalloc(u_int32_t dst); /* host order; NULL if none */
void		rtfree(struct rtentry* rt);
int		rt_add(u_int32_t dst, u_int32_t mask, u_int32_t gw, struct ifnet* ifp, int flags);
void		rt_delete_if(struct ifnet* ifp);
#endif

#endif
