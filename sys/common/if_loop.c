#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <net/if.h>
#include <net/if_ether.h>

#include <stdlib.h>
#include <string.h>

#define LOMTU 16384

static struct ifnet loif;

static int looutput(struct ifnet* ifp, struct mbuf* m, struct sockaddr* dst, struct rtentry* rt) {
	(void)rt;

	if(dst == NULL || dst->sa_family != AF_INET) {
		m_freem(m);
		return EAFNOSUPPORT;
	}
	if(!(ifp->if_flags & IFF_UP)) {
		m_freem(m);
		return ENETDOWN;
	}

	m->m_pkthdr.rcvif = ifp;
	ifp->if_opackets++;
	ifp->if_obytes += m->m_pkthdr.len;
	ifp->if_ipackets++;
	ifp->if_ibytes += m->m_pkthdr.len;

	ether_deliver(ifp, ETHERTYPE_IP, m);
	return 0;
}

void loattach(void) {
	struct ifnet* ifp = &loif;

	memset(ifp, 0, sizeof(*ifp));
	strcpy(ifp->if_name, "lo");
	ifp->if_unit	= 0;
	ifp->if_mtu	= LOMTU;
	ifp->if_flags	= IFF_UP | IFF_LOOPBACK | IFF_RUNNING;
	ifp->if_type	= IFT_LOOP;
	ifp->if_hdrlen	= 0;
	ifp->if_addrlen = 0;
	ifp->if_output	= looutput;
	if_attach(ifp);
}
