#include <sys/types.h>
#include <sys/mbuf.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include "in_var.h"
#include "ip_var.h"

#include <stddef.h>
#include <string.h>

void icmp_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst) {
	struct icmp ic;
	int	    len = m->m_pkthdr.len - iphlen;

	if(len < ICMP_MINLEN) {
		m_freem(m);
		return;
	}
	m_adj(m, iphlen);
	if(in_cksum(m, len) != 0) {
		m_freem(m);
		return;
	}
	m_copydata(m, 0, ICMP_MINLEN, (char*)&ic);
	if(ic.icmp_type != ICMP_ECHO) {
		m_freem(m);
		return;
	}
	{
		struct icmp* p;

		m = m_pullup(m, ICMP_MINLEN);
		if(m == NULL) return;
		p		= mtod(m, struct icmp*);
		p->icmp_type	= ICMP_ECHOREPLY;
		p->icmp_code	= 0;
		p->icmp_cksum	= 0;
		p->icmp_cksum	= htons(in_cksum(m, len));
		m->m_pkthdr.len = len;
		ip_output(m, dst, src, IPPROTO_ICMP);
	}
}

void ip_input(struct ifnet* ifp, struct mbuf* m) {
	struct ip ip;
	int	  hlen, len;
	u_int32_t src, dst;

	if(m->m_pkthdr.len < 20) {
		m_freem(m);
		return;
	}
	m = m_pullup(m, 20);
	if(m == NULL) return;
	memcpy(&ip, mtod(m, void*), IP_HDR_LEN);

	if(IP_V(&ip) != IPVERSION) {
		m_freem(m);
		return;
	}
	hlen = IP_HL(&ip) * 4;
	if(hlen < 20 || hlen > m->m_pkthdr.len) {
		m_freem(m);
		return;
	}
	if(in_cksum(m, hlen) != 0) {
		m_freem(m);
		return;
	}
	len = ntohs(ip.ip_len);
	if(len < hlen || len > m->m_pkthdr.len) {
		m_freem(m); /* truncated */
		return;
	}
	if(len < m->m_pkthdr.len) m_adj(m, len - m->m_pkthdr.len);
	m->m_pkthdr.len = len;

	src = ntohl(ip.ip_src.s_addr);
	dst = ntohl(ip.ip_dst.s_addr);

	if(in_localaddr(dst) == NULL && !in_broadcast(dst)) {
		m_freem(m); /* not for us; no forwarding */
		return;
	}
	if(ntohs(ip.ip_off) & (IP_MF | IP_OFFMASK)) {
		m_freem(m); /* fragments dropped */
		return;
	}

	switch(ip.ip_p) {
	case IPPROTO_ICMP:
		rip_input(m, hlen, src, dst);
		icmp_input(m, hlen, src, dst);
		break;
	case IPPROTO_UDP:
		udp_input(m, hlen, src, dst);
		break;
	case IPPROTO_TCP:
		tcp_input(m, hlen, src, dst);
		break;
	default:
		m_freem(m);
		break;
	}
}
