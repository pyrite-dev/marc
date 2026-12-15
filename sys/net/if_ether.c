#include <sys/types.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <net/if.h>
#include <net/if_ether.h>
#include <netinet/in.h>
#include "../netinet/in_var.h"
#include "if_ether_var.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define ARPHRD_ETHER  1
#define ARPOP_REQUEST 1
#define ARPOP_REPLY   2
#define ARP_WIRE_LEN  28 /* sizeof(struct arphdr) may pad */

struct arphdr {
	unsigned short ar_hrd;
	unsigned short ar_pro;
	unsigned char  ar_hln;
	unsigned char  ar_pln;
	unsigned short ar_op;
	unsigned char  ar_sha[6];
	unsigned char  ar_spa[4];
	unsigned char  ar_tha[6];
	unsigned char  ar_tpa[4];
};

#define ARP_CACHE_SIZE 32
#define ARP_EXPIRE     (20 * 60) /* seconds */

struct arp_entry {
	int	      valid;
	int	      complete;
	int	      perm;
	u_int32_t     addr; /* host order */
	unsigned char mac[6];
	struct ifnet* ifp;
	struct mbuf*  held;   /* one queued packet */
	unsigned long expire; /* tick */
	unsigned long last_req;
};

static struct arp_entry arp_cache[ARP_CACHE_SIZE];

static u_int32_t get32(const unsigned char* p) {
	return ((u_int32_t)p[0] << 24) | ((u_int32_t)p[1] << 16) | ((u_int32_t)p[2] << 8) | p[3];
}

static void put32(unsigned char* p, u_int32_t v) {
	p[0] = v >> 24;
	p[1] = v >> 16;
	p[2] = v >> 8;
	p[3] = v;
}

static struct arp_entry* arp_lookup(u_int32_t addr, struct ifnet* ifp, int create) {
	int		  i;
	struct arp_entry* free_e = NULL;

	for(i = 0; i < ARP_CACHE_SIZE; i++) {
		struct arp_entry* e = &arp_cache[i];

		if(e->valid && e->addr == addr && e->ifp == ifp) return e;
		if(!e->valid && free_e == NULL) free_e = e;
	}
	if(!create) return NULL;
	if(free_e == NULL) {
		int i;

		free_e = &arp_cache[0];
		for(i = 0; i < ARP_CACHE_SIZE; i++) {
			if(!arp_cache[i].perm) {
				free_e = &arp_cache[i];
				break;
			}
		}
	}
	if(free_e->held != NULL) m_freem(free_e->held);
	memset(free_e, 0, sizeof(*free_e));
	free_e->valid = 1;
	free_e->addr  = addr;
	free_e->ifp   = ifp;
	return free_e;
}

static void arp_send(struct ifnet* ifp, int op, const unsigned char* tha, u_int32_t tpa) {
	struct in_ifaddr*	   ia = in_ifaddr_of(ifp);
	struct mbuf*		   m;
	struct arphdr*		   ah;
	static const unsigned char bcast[6] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};

	if(ia == NULL) return;
	MGETHDR(m, M_DONTWAIT, MT_DATA);
	if(m == NULL) return;
	m->m_data += 32; /* room for ether header prepend */
	ah = mtod(m, struct arphdr*);
	memset(ah, 0, ARP_WIRE_LEN);
	ah->ar_hrd = htons(ARPHRD_ETHER);
	ah->ar_pro = htons(ETHERTYPE_IP);
	ah->ar_hln = 6;
	ah->ar_pln = 4;
	ah->ar_op  = htons((unsigned short)op);
	memcpy(ah->ar_sha, ifp->if_enaddr, 6);
	put32(ah->ar_spa, ia->ia_addr);
	if(tha != NULL) memcpy(ah->ar_tha, tha, 6);
	put32(ah->ar_tpa, tpa);
	m->m_len	= ARP_WIRE_LEN;
	m->m_pkthdr.len = ARP_WIRE_LEN;
	ether_output(ifp, m, ETHERTYPE_ARP, op == ARPOP_REQUEST ? bcast : tha);
}

int arp_resolve(struct ifnet* ifp, u_int32_t dst, struct mbuf* m, unsigned char* mac) {
	struct arp_entry* e = arp_lookup(dst, ifp, 1);

	if(e == NULL) {
		m_freem(m);
		return ENOBUFS;
	}
	if(e->complete && (e->perm || (long)(ticks - e->expire) < 0)) {
		memcpy(mac, e->mac, 6);
		return 0;
	}
	e->complete = 0;
	if(e->held != NULL) m_freem(e->held);
	e->held = m;
	if(e->last_req == 0 || (long)(ticks - e->last_req) >= hz) {
		e->last_req = ticks;
		arp_send(ifp, ARPOP_REQUEST, NULL, dst);
	}
	return EWOULDBLOCK;
}

void arp_input(struct ifnet* ifp, struct mbuf* m) {
	struct arphdr	  ah;
	u_int32_t	  spa, tpa;
	struct in_ifaddr* ia;
	struct arp_entry* e;

	if(m->m_pkthdr.len < ARP_WIRE_LEN) {
		m_freem(m);
		return;
	}
	m_copydata(m, 0, ARP_WIRE_LEN, (char*)&ah);
	m_freem(m);

	if(ntohs(ah.ar_hrd) != ARPHRD_ETHER || ntohs(ah.ar_pro) != ETHERTYPE_IP ||
	   ah.ar_hln != 6 || ah.ar_pln != 4) return;

	spa = get32(ah.ar_spa);
	tpa = get32(ah.ar_tpa);
	ia  = in_ifaddr_of(ifp);

	e = arp_lookup(spa, ifp, 1);
	if(e != NULL) {
		memcpy(e->mac, ah.ar_sha, 6);
		e->complete = 1;
		e->expire   = ticks + (unsigned long)ARP_EXPIRE * (unsigned long)hz;
		if(e->held != NULL) {
			struct mbuf* held = e->held;
			e->held		  = NULL;
			ether_output(ifp, held, ETHERTYPE_IP, e->mac);
		}
	}

	if(ntohs(ah.ar_op) == ARPOP_REQUEST && ia != NULL && tpa == ia->ia_addr) {
		arp_send(ifp, ARPOP_REPLY, ah.ar_sha, spa);
	}
}

int arp_get(u_int32_t addr, struct ifnet* ifp, int index, u_int32_t* out_addr, unsigned char* mac, int* flags, struct ifnet** out_ifp) {
	int i;
	int seen = 0;

	for(i = 0; i < ARP_CACHE_SIZE; i++) {
		struct arp_entry* e = &arp_cache[i];

		if(!e->valid) continue;
		if(ifp != NULL && e->ifp != ifp) continue;
		if(addr != 0) {
			if(e->addr != addr) continue;
		} else {
			if(seen++ != index) continue;
		}
		*out_addr = e->addr;
		memcpy(mac, e->mac, 6);
		*flags = 0x01;			/* ATF_INUSE */
		if(e->complete) *flags |= 0x02; /* ATF_COM */
		if(e->perm) *flags |= 0x04;	/* ATF_PERM */
		*out_ifp = e->ifp;
		return 0;
	}
	return ENXIO;
}

int arp_set(u_int32_t addr, const unsigned char* mac, struct ifnet* ifp, int perm) {
	struct arp_entry* e = arp_lookup(addr, ifp, 1);

	if(e == NULL) return ENOBUFS;
	memcpy(e->mac, mac, 6);
	e->complete = 1;
	e->perm	    = perm;
	e->expire   = ticks + (unsigned long)ARP_EXPIRE * (unsigned long)hz;
	if(e->held != NULL) {
		struct mbuf* held = e->held;

		e->held = NULL;
		ether_output(ifp, held, ETHERTYPE_IP, e->mac);
	}
	return 0;
}

int arp_delete(u_int32_t addr, struct ifnet* ifp) {
	int i;

	for(i = 0; i < ARP_CACHE_SIZE; i++) {
		struct arp_entry* e = &arp_cache[i];

		if(!e->valid || e->addr != addr) continue;
		if(ifp != NULL && e->ifp != ifp) continue;
		if(e->held != NULL) m_freem(e->held);
		memset(e, 0, sizeof(*e));
		return 0;
	}
	return ENXIO;
}
