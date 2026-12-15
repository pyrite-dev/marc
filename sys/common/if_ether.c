#include <sys/errno.h>
#include <sys/mbuf.h>
#include <net/if.h>
#include <net/if_ether.h>

#include <stdlib.h>
#include <string.h>

unsigned long ether_dropped;

struct ether_handler {
	struct ether_handler* next;
	unsigned short	      type;
	ether_input_fn	      fn;
};

static struct ether_handler* ether_handlers;
static spinlock_t	     ether_lock;
static int		     ether_lock_init;

static unsigned short ether_ntohs(unsigned short v) {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	return (v >> 8) | (v << 8);
#else
	return v;
#endif
}

int ether_register_input(unsigned short type, ether_input_fn fn) {
	struct ether_handler* h;
	intr_flags_t	      flags;

	if(!ether_lock_init) {
		spinlock_init(&ether_lock);
		ether_lock_init = 1;
	}

	flags = spinlock_lock_irqsave(&ether_lock);
	for(h = ether_handlers; h != NULL; h = h->next) {
		if(h->type == type) {
			h->fn = fn;
			spinlock_unlock_irqrestore(&ether_lock, flags);
			return 0;
		}
	}
	spinlock_unlock_irqrestore(&ether_lock, flags);

	if(fn == NULL) return 0;
	h = malloc(sizeof(*h));
	if(h == NULL) return ENOMEM;
	h->type = type;
	h->fn	= fn;

	flags	       = spinlock_lock_irqsave(&ether_lock);
	h->next	       = ether_handlers;
	ether_handlers = h;
	spinlock_unlock_irqrestore(&ether_lock, flags);
	return 0;
}

void ether_deliver(struct ifnet* ifp, unsigned short type, struct mbuf* m) {
	struct ether_handler* h;
	ether_input_fn	      fn = NULL;
	intr_flags_t	      flags;

	if(ether_lock_init) {
		flags = spinlock_lock_irqsave(&ether_lock);
		for(h = ether_handlers; h != NULL; h = h->next) {
			if(h->type == type) {
				fn = h->fn;
				break;
			}
		}
		spinlock_unlock_irqrestore(&ether_lock, flags);
	}

	if(fn == NULL) {
		ether_dropped++;
		m_freem(m);
		return;
	}
	fn(ifp, m);
}

void ether_input(struct ifnet* ifp, struct mbuf* m) {
	struct ether_header eh;
	unsigned short	    type;

	if(m->m_pkthdr.len < ETHER_HDR_LEN) {
		ether_dropped++;
		ifp->if_ierrors++;
		m_freem(m);
		return;
	}
	m_copydata(m, 0, ETHER_HDR_LEN, (char*)&eh);
	type = ether_ntohs(eh.ether_type);
	m_adj(m, ETHER_HDR_LEN);
	m->m_pkthdr.rcvif = ifp;

	ifp->if_ipackets++;
	ifp->if_ibytes += m->m_pkthdr.len + ETHER_HDR_LEN;

	ether_deliver(ifp, type, m);
}

int ether_output(struct ifnet* ifp, struct mbuf* m, unsigned short type, const unsigned char* dhost) {
	struct ether_header* eh;

	/* grow chain if the head has no room */
	if(M_LEADINGSPACE(m) < ETHER_HDR_LEN || !(m->m_flags & M_PKTHDR)) {
		struct mbuf* n;

		MGETHDR(n, M_DONTWAIT, MT_HEADER);
		if(n == NULL) {
			m_freem(m);
			return ENOBUFS;
		}
		n->m_next	  = m;
		n->m_pkthdr.len	  = m->m_pkthdr.len;
		n->m_pkthdr.rcvif = m->m_pkthdr.rcvif;
		n->m_len	  = 0;
		n->m_data += ETHER_HDR_LEN; /* room for header below */
		m = n;
	}
	m->m_data -= ETHER_HDR_LEN;
	m->m_len += ETHER_HDR_LEN;
	m->m_pkthdr.len += ETHER_HDR_LEN;

	eh = mtod(m, struct ether_header*);
	memcpy(eh->ether_dhost, dhost, ETHER_ADDR_LEN);
	memcpy(eh->ether_shost, ifp->if_enaddr, ETHER_ADDR_LEN);
	eh->ether_type = ether_ntohs(type);

	return ifp->if_output(ifp, m, NULL, NULL);
}
