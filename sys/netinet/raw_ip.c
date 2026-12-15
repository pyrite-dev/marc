/*
 * Raw IP, Lite2 netinet/raw_ip.c shaped.  Only IPPROTO_ICMP is
 * supported; that is what ping needs.  Caller holds net_lock.
 * Received packets are delivered with the IP header, as BSD.
 */

#include <sys/types.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/protosw.h>
#include <sys/inet_glue.h>
#include <netinet/in.h>
#include "in_pcb.h"
#include "in_var.h"
#include "ip_var.h"

#include <stddef.h>
#include <string.h>

static struct mbuf* rip_copy(struct mbuf* m, int len) {
	struct mbuf*  head = NULL;
	struct mbuf** tail = &head;
	int	      off  = 0;

	while(off < len) {
		struct mbuf* n;
		int	     seg = len - off;
		int	     space;

		n = head == NULL ? m_gethdr(M_DONTWAIT, MT_DATA) : m_get(M_DONTWAIT, MT_DATA);
		if(n == NULL) {
			m_freem(head);
			return NULL;
		}
		space = M_TRAILINGSPACE(n);
		if(seg > space) {
			if(m_clget(n, M_DONTWAIT)) space = M_TRAILINGSPACE(n);
			if(seg > space) seg = space;
		}
		m_copydata(m, off, seg, n->m_data);
		n->m_len = seg;
		off += seg;
		*tail = n;
		tail  = &n->m_next;
	}
	if(head != NULL) head->m_pkthdr.len = len;
	return head;
}

void rip_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst) {
	struct inpcb* inp;
	int	      len = m->m_pkthdr.len;

	(void)iphlen;
	for(inp = ripcb.head; inp != NULL; inp = inp->inp_next) {
		struct mbuf*	      copy;
		struct mbuf*	      soname;
		struct sockaddr_in* sin;

		if(inp->inp_socket == NULL) continue;
		if(inp->inp_laddr != 0 && inp->inp_laddr != dst) continue;
		if(inp->inp_faddr != 0 && inp->inp_faddr != src) continue;
		if(inp->inp_flags & INP_SHUT_RD) continue;
		if(inp->inp_rcv.sb_cc + (u_int)len > inp->inp_rcv.sb_hiwat) continue;

		copy = rip_copy(m, len);
		if(copy == NULL) continue;
		MGETHDR(soname, M_DONTWAIT, MT_SONAME);
		if(soname == NULL) {
			m_freem(copy);
			continue;
		}
		sin = mtod(soname, struct sockaddr_in*);
		memset(sin, 0, sizeof(*sin));
		sin->sin_len	     = sizeof(*sin);
		sin->sin_family	     = AF_INET;
		sin->sin_addr.s_addr = htonl(src);
		soname->m_len	     = sizeof(*sin);
		soname->m_next	     = copy;
		soname->m_pkthdr.len = len;
		sbappendrecord(&inp->inp_rcv, soname);
		inp_wakeup_read(inp);
	}
}

int rip_usrreq(struct socket* so, int req, struct mbuf* m, struct sockaddr* nam, struct mbuf* control) {
	struct inpcb* inp = (struct inpcb*)so->data;

	(void)m;
	(void)control;
	switch(req) {
	case PRU_ATTACH:
		return in_pcballoc(so, &ripcb, IPPROTO_ICMP);
	case PRU_DETACH:
		if(inp != NULL) {
			so->data = NULL;
			in_pcbdetach(inp);
		}
		return 0;
	case PRU_BIND:
	{
		struct sockaddr_in* sin	 = (struct sockaddr_in*)nam;
		u_int32_t	    addr = ntohl(sin->sin_addr.s_addr);

		if(addr != 0 && in_localaddr(addr) == NULL) return EADDRNOTAVAIL;
		inp->inp_laddr = addr;
		return 0;
	}
	case PRU_CONNECT:
	{
		struct sockaddr_in* sin = (struct sockaddr_in*)nam;

		inp->inp_faddr = ntohl(sin->sin_addr.s_addr);
		inp->inp_flags |= INP_CONNECTED;
		return 0;
	}
	case PRU_DISCONNECT:
		inp->inp_faddr = 0;
		inp->inp_flags &= ~INP_CONNECTED;
		return 0;
	default:
		return EOPNOTSUPP;
	}
}
