#include <sys/types.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <sys/socketvar.h>
#include <sys/protosw.h>
#include <sys/inet_glue.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <netinet/udp.h>
#include "in_pcb.h"
#include "in_var.h"
#include "ip_var.h"

#include <stddef.h>
#include <string.h>

static void udp_icmp_unreach(u_int32_t src, u_int32_t dst, struct mbuf* m, int iphlen) {
	struct mbuf*   n;
	unsigned char* p;
	int	       quote = iphlen + 8;

	if(m->m_pkthdr.len < quote) quote = m->m_pkthdr.len;
	MGETHDR(n, M_DONTWAIT, MT_DATA);
	if(n == NULL) return;
	n->m_data += 64;
	p = mtod(n, unsigned char*);
	memset(p, 0, 8);
	p[0] = ICMP_UNREACH;
	p[1] = ICMP_UNREACH_PORT;
	m_copydata(m, 0, quote, (char*)p + 8);
	n->m_len	= 8 + quote;
	n->m_pkthdr.len = 8 + quote;
	{
		unsigned short sum = in_cksum(n, n->m_pkthdr.len);
		p[2]		   = sum >> 8;
		p[3]		   = sum & 0xff;
	}
	ip_output(n, dst, src, IPPROTO_ICMP);
}

void udp_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst) {
	struct udphdr	    uh;
	struct inpcb*	    inp;
	int		    len = m->m_pkthdr.len - iphlen;
	u_short		    sport, dport;
	struct mbuf*	    soname;
	struct sockaddr_in* sin;

	if(len < (int)sizeof(uh)) {
		m_freem(m);
		return;
	}
	m_copydata(m, iphlen, sizeof(uh), (char*)&uh);
	if(ntohs(uh.uh_ulen) < sizeof(uh) || ntohs(uh.uh_ulen) > len) {
		m_freem(m);
		return;
	}
	len   = ntohs(uh.uh_ulen);
	sport = ntohs(uh.uh_sport);
	dport = ntohs(uh.uh_dport);
	inp   = in_pcblookup(&udb, src, sport, dst, dport);
	if(inp == NULL || inp->inp_socket == NULL) {
		if(!in_broadcast(dst)) udp_icmp_unreach(src, dst, m, iphlen);
		m_freem(m);
		return;
	}
	if(uh.uh_sum != 0) {
		struct mbuf* seg = m;
		int	     off = iphlen;

		m_adj(m, iphlen);
		if(in_cksum_pseudo(m, len, src, dst, IPPROTO_UDP) != 0) {
			m_freem(m);
			return;
		}
		seg    = m;
		iphlen = 0;
	} else {
		m_adj(m, iphlen);
	}
	if(inp->inp_flags & INP_SHUT_RD) {
		m_freem(m);
		return;
	}
	m_adj(m, sizeof(uh));
	len -= sizeof(uh);
	if(len < m->m_pkthdr.len) m_adj(m, len - m->m_pkthdr.len);
	m->m_pkthdr.len = len;

	if(inp->inp_rcv.sb_cc + (u_int)len > inp->inp_rcv.sb_hiwat) {
		m_freem(m);
		return;
	}

	MGETHDR(soname, M_DONTWAIT, MT_SONAME);
	if(soname == NULL) {
		m_freem(m);
		return;
	}
	sin = mtod(soname, struct sockaddr_in*);
	memset(sin, 0, sizeof(*sin));
	sin->sin_len	     = sizeof(*sin);
	sin->sin_family	     = AF_INET;
	sin->sin_port	     = htons(sport);
	sin->sin_addr.s_addr = htonl(src);
	soname->m_len	     = sizeof(*sin);
	soname->m_next	     = m;
	soname->m_pkthdr.len = len;
	sbappendrecord(&inp->inp_rcv, soname);
	inp_wakeup_read(inp);
}

int udp_output(struct inpcb* inp, struct mbuf* m, u_int32_t dst, u_short dport) {
	struct udphdr* uh;
	int	       len = m->m_pkthdr.len + sizeof(struct udphdr);
	u_int32_t      src = inp->inp_laddr;
	unsigned short sum;

	if(src == 0) src = in_selectsrc(dst);
	if(src == 0) {
		m_freem(m);
		return EADDRNOTAVAIL;
	}
	if((m->m_flags & M_PKTHDR) && M_LEADINGSPACE(m) >= (int)sizeof(struct udphdr)) {
		m->m_data -= sizeof(struct udphdr);
		m->m_len += sizeof(struct udphdr);
		m->m_pkthdr.len += sizeof(struct udphdr);
	} else {
		struct mbuf* n;

		MGETHDR(n, M_DONTWAIT, MT_HEADER);
		if(n == NULL) {
			m_freem(m);
			return ENOBUFS;
		}
		n->m_next	= m;
		n->m_pkthdr.len = len;
		n->m_data += MHLEN - sizeof(struct udphdr);
		n->m_len = sizeof(struct udphdr);
		m	 = n;
	}
	uh	     = mtod(m, struct udphdr*);
	uh->uh_sport = htons(inp->inp_lport);
	uh->uh_dport = htons(dport);
	uh->uh_ulen  = htons((unsigned short)len);
	uh->uh_sum   = 0;
	sum	     = in_cksum_pseudo(m, len, src, dst, IPPROTO_UDP);
	uh->uh_sum   = htons(sum == 0 ? 0xffff : sum);
	return ip_output(m, src, dst, IPPROTO_UDP);
}

int udp_usrreq(struct socket* so, int req, struct mbuf* m, struct sockaddr* nam, struct mbuf* control) {
	struct inpcb* inp = (struct inpcb*)so->data;

	switch(req) {
	case PRU_ATTACH:
		return in_pcballoc(so, &udb, IPPROTO_UDP);
	case PRU_DETACH:
		if(inp != NULL) {
			so->data = NULL;
			in_pcbdetach(inp);
		}
		return 0;
	case PRU_BIND:
	{
		struct sockaddr_in* sin = (struct sockaddr_in*)nam;

		return in_pcbbind(inp, ntohl(sin->sin_addr.s_addr), ntohs(sin->sin_port));
	}
	case PRU_CONNECT:
	{
		struct sockaddr_in* sin = (struct sockaddr_in*)nam;

		return in_pcbconnect(inp, ntohl(sin->sin_addr.s_addr), ntohs(sin->sin_port));
	}
	case PRU_DISCONNECT:
		inp->inp_faddr = 0;
		inp->inp_fport = 0;
		inp->inp_flags &= ~INP_CONNECTED;
		return 0;
	default:
		return EOPNOTSUPP;
	}
}
