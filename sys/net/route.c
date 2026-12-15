#include <sys/types.h>
#include <sys/errno.h>
#include <net/if.h>
#include "route.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static struct rtentry* routes;

struct rtentry* rtalloc(u_int32_t dst) {
	struct rtentry* rt;
	struct rtentry* best	= NULL;
	int		bestlen = -1;

	for(rt = routes; rt != NULL; rt = rt->rt_next) {
		int	  len  = 0;
		u_int32_t mask = rt->rt_mask;

		if((dst & mask) != (rt->rt_dst & mask)) continue;
		while(mask) {
			len += mask & 1;
			mask >>= 1;
		}
		if(len > bestlen) {
			best	= rt;
			bestlen = len;
		}
	}
	if(best != NULL) best->rt_refcnt++;
	return best;
}

void rtfree(struct rtentry* rt) {
	if(rt != NULL && rt->rt_refcnt > 0) rt->rt_refcnt--;
}

int rt_add(u_int32_t dst, u_int32_t mask, u_int32_t gw, struct ifnet* ifp, int flags) {
	struct rtentry* rt;

	for(rt = routes; rt != NULL; rt = rt->rt_next) {
		if(rt->rt_dst == (dst & mask) && rt->rt_mask == mask && rt->rt_ifp == ifp) {
			rt->rt_gateway = gw;
			rt->rt_flags   = flags | RTF_UP;
			return 0;
		}
	}
	rt = malloc(sizeof(*rt));
	if(rt == NULL) return ENOMEM;
	memset(rt, 0, sizeof(*rt));
	rt->rt_dst     = dst & mask;
	rt->rt_mask    = mask;
	rt->rt_gateway = gw;
	rt->rt_ifp     = ifp;
	rt->rt_flags   = flags | RTF_UP;
	rt->rt_next    = routes;
	routes	       = rt;
	return 0;
}

void rt_delete_if(struct ifnet* ifp) {
	struct rtentry** pp = &routes;

	while(*pp != NULL) {
		struct rtentry* rt = *pp;

		/* gateway routes survive address reconfiguration */
		if(rt->rt_ifp == ifp && !(rt->rt_flags & RTF_GATEWAY)) {
			*pp = rt->rt_next;
			free(rt);
		} else {
			pp = &rt->rt_next;
		}
	}
}

int rt_delete(u_int32_t dst, u_int32_t mask, struct ifnet* ifp) {
	struct rtentry** pp = &routes;

	while(*pp != NULL) {
		struct rtentry* rt = *pp;

		if(rt->rt_dst == (dst & mask) && rt->rt_mask == mask &&
		   (ifp == NULL || rt->rt_ifp == ifp)) {
			*pp = rt->rt_next;
			free(rt);
			return 0;
		}
		pp = &rt->rt_next;
	}
	return ESRCH;
}

struct rtentry* rt_get(int index) {
	struct rtentry* rt;

	for(rt = routes; rt != NULL && index > 0; rt = rt->rt_next) index--;
	return rt;
}
