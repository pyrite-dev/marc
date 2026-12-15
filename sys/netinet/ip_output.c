#include <sys/types.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <net/if.h>
#include <net/if_ether.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include "in_var.h"
#include "ip_var.h"
#include "../net/route.h"
#include "../net/if_ether_var.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static u_short ip_id;

static struct mbuf* ip_prepend(struct mbuf* m, int len) {
	if((m->m_flags & M_PKTHDR) && M_LEADINGSPACE(m) >= len) {
		m->m_data -= len;
		m->m_len += len;
		m->m_pkthdr.len += len;
		return m;
	}
	{
		struct mbuf* n;

		MGETHDR(n, M_DONTWAIT, MT_HEADER);
		if(n == NULL) {
			m_freem(m);
			return NULL;
		}
		n->m_next	  = m;
		n->m_pkthdr.len	  = m->m_pkthdr.len + len;
		n->m_pkthdr.rcvif = m->m_pkthdr.rcvif;
		n->m_data += MHLEN - len;
		n->m_len = len;
		return n;
	}
}

static int ip_send_if(struct ifnet* ifp, struct mbuf* m, u_int32_t dst, u_int32_t nexthop) {
	if(ifp->if_type == IFT_LOOP) {
		struct sockaddr_in sin;

		memset(&sin, 0, sizeof(sin));
		sin.sin_len	    = sizeof(sin);
		sin.sin_family	    = AF_INET;
		sin.sin_addr.s_addr = htonl(dst);
		return ifp->if_output(ifp, m, (struct sockaddr*)&sin, NULL);
	}
	if(in_broadcast(dst)) {
		static const unsigned char bcast[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

		return ether_output(ifp, m, ETHERTYPE_IP, bcast);
	}
	{
		unsigned char mac[6];
		int	      error = arp_resolve(ifp, nexthop, m, mac);

		if(error == EWOULDBLOCK) return 0; /* queued in ARP */
		if(error != 0) return error;	   /* m freed */
		return ether_output(ifp, m, ETHERTYPE_IP, mac);
	}
}

static int ip_fragment_send(struct ifnet* ifp, struct mbuf* m, u_int32_t src, u_int32_t dst, int proto, u_int32_t nexthop) {
	int	payload = m->m_pkthdr.len;
	int	maxfrag = (ifp->if_mtu - 20) & ~7;
	int	off	= 0;
	int	error	= 0;
	u_short id	= ip_id++;

	while(off < payload) {
		int	     chunk = payload - off;
		struct mbuf* f;
		struct ip*   ip;
		int	     more;

		if(chunk > maxfrag) chunk = maxfrag;
		more = off + chunk < payload;

		MGETHDR(f, M_DONTWAIT, MT_DATA);
		if(f == NULL) {
			error = ENOBUFS;
			break;
		}
		if(chunk + 20 > MHLEN && !m_clget(f, M_DONTWAIT)) {
			m_freem(f);
			error = ENOBUFS;
			break;
		}
		f->m_data += 32;
		ip = mtod(f, struct ip*);
		m_copydata(m, off, chunk, (char*)(ip + 1));
		f->m_len	= 20 + chunk;
		f->m_pkthdr.len = 20 + chunk;

		memset(ip, 0, IP_HDR_LEN);
		ip->ip_vhl	  = (IPVERSION << 4) | 5;
		ip->ip_len	  = htons((unsigned short)(20 + chunk));
		ip->ip_id	  = htons(id);
		ip->ip_off	  = htons((unsigned short)((off / 8) | (more ? IP_MF : 0)));
		ip->ip_ttl	  = IPDEFTTL;
		ip->ip_p	  = (unsigned char)proto;
		ip->ip_src.s_addr = htonl(src);
		ip->ip_dst.s_addr = htonl(dst);
		ip->ip_sum	  = htons(in_cksum(f, 20));

		error = ip_send_if(ifp, f, dst, nexthop);
		if(error != 0) break;
		off += chunk;
	}
	m_freem(m);
	return error;
}

int ip_output(struct mbuf* m, u_int32_t src, u_int32_t dst, int proto) {
	struct ifnet*	ifp;
	struct rtentry* rt	= NULL;
	u_int32_t	nexthop = dst;
	struct ip*	ip;
	int		payload = m->m_pkthdr.len;

	if(src == 0) src = in_selectsrc(dst);
	if(src == 0) {
		m_freem(m);
		return EADDRNOTAVAIL;
	}

	if(in_localaddr(dst) != NULL || dst == INADDR_LOOPBACK) {
		ifp = ifunit("lo0");
		if(ifp == NULL) {
			m_freem(m);
			return ENETDOWN;
		}
	} else {
		rt = rtalloc(dst);
		if(rt == NULL) {
			m_freem(m);
			return ENETUNREACH;
		}
		ifp = rt->rt_ifp;
		if(rt->rt_gateway != 0) nexthop = rt->rt_gateway;
	}
	if(!(ifp->if_flags & IFF_UP)) {
		if(rt != NULL) rtfree(rt);
		m_freem(m);
		return ENETDOWN;
	}

	if(payload + 20 > ifp->if_mtu) {
		int error = ip_fragment_send(ifp, m, src, dst, proto, nexthop);

		if(rt != NULL) rtfree(rt);
		return error;
	}

	m = ip_prepend(m, 20);
	if(m == NULL) {
		if(rt != NULL) rtfree(rt);
		return ENOBUFS;
	}
	ip = mtod(m, struct ip*);
	memset(ip, 0, IP_HDR_LEN);
	ip->ip_vhl	  = (IPVERSION << 4) | 5;
	ip->ip_len	  = htons((unsigned short)(20 + payload));
	ip->ip_id	  = htons(ip_id++);
	ip->ip_ttl	  = IPDEFTTL;
	ip->ip_p	  = (unsigned char)proto;
	ip->ip_src.s_addr = htonl(src);
	ip->ip_dst.s_addr = htonl(dst);
	ip->ip_sum	  = htons(in_cksum(m, 20));

	{
		int error = ip_send_if(ifp, m, dst, nexthop);

		if(rt != NULL) rtfree(rt);
		return error;
	}
}
