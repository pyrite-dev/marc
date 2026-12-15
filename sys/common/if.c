#include <sys/cons.h>
#include <sys/errno.h>
#include <sys/mbuf.h>
#include <net/if.h>

#include <stdlib.h>
#include <string.h>

struct ifnet* ifnet;

static int if_index_next = 1;

void loattach(void);

void if_init(void) {
	loattach();
}

void if_attach(struct ifnet* ifp) {
	struct ifnet** p;

	ifp->if_index = if_index_next++;
	if(ifp->if_snd.ifq_maxlen == 0) ifp->if_snd.ifq_maxlen = IFQ_MAXLEN;
	spinlock_init(&ifp->if_snd.ifq_lock);

	for(p = &ifnet; *p != NULL; p = &(*p)->if_next) {
	}
	*p = ifp;

	kprintf("%s%d: mtu %d\r\n", ifp->if_name, ifp->if_unit, ifp->if_mtu);
}

struct ifnet* ifunit(const char* name) {
	struct ifnet* ifp;
	char	      buf[IFNAMSIZ];

	for(ifp = ifnet; ifp != NULL; ifp = ifp->if_next) {
		snprintf(buf, sizeof(buf), "%s%d", ifp->if_name, ifp->if_unit);
		if(strcmp(buf, name) == 0) return ifp;
	}
	return NULL;
}

struct ifnet* if_by_index(int index) {
	struct ifnet* ifp;

	for(ifp = ifnet; ifp != NULL; ifp = ifp->if_next) {
		if(ifp->if_index == index) return ifp;
	}
	return NULL;
}

int if_enqueue(struct ifnet* ifp, struct mbuf* m) {
	struct ifqueue* ifq = &ifp->if_snd;
	intr_flags_t	flags;

	flags = spinlock_lock_irqsave(&ifq->ifq_lock);
	if(ifq->ifq_len >= ifq->ifq_maxlen) {
		ifq->ifq_drops++;
		spinlock_unlock_irqrestore(&ifq->ifq_lock, flags);
		m_freem(m);
		return ENOBUFS;
	}
	m->m_nextpkt = NULL;
	if(ifq->ifq_tail != NULL) {
		ifq->ifq_tail->m_nextpkt = m;
	} else {
		ifq->ifq_head = m;
	}
	ifq->ifq_tail = m;
	ifq->ifq_len++;
	spinlock_unlock_irqrestore(&ifq->ifq_lock, flags);
	return 0;
}

struct mbuf* if_dequeue(struct ifnet* ifp) {
	struct ifqueue* ifq = &ifp->if_snd;
	struct mbuf*	m;
	intr_flags_t	flags;

	flags = spinlock_lock_irqsave(&ifq->ifq_lock);
	m     = ifq->ifq_head;
	if(m != NULL) {
		ifq->ifq_head = m->m_nextpkt;
		if(ifq->ifq_head == NULL) ifq->ifq_tail = NULL;
		m->m_nextpkt = NULL;
		ifq->ifq_len--;
	}
	spinlock_unlock_irqrestore(&ifq->ifq_lock, flags);
	return m;
}

int if_qempty(struct ifnet* ifp) {
	return ifp->if_snd.ifq_head == NULL;
}
