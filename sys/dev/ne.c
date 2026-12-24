#include <sys/cons.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/interrupt.h>
#include <sys/io.h>
#include <sys/mbuf.h>
#include <sys/bus.h>
#include <net/if.h>
#include <net/if_ether.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NE_DATA	 0x10
#define NE_RESET 0x1f

/* page 0 */
#define NE_CR	  0x00
#define NE_PSTART 0x01
#define NE_PSTOP  0x02
#define NE_BNRY	  0x03
#define NE_TSR	  0x04 /* read */
#define NE_TPSR	  0x04 /* write */
#define NE_TBCR0  0x05
#define NE_TBCR1  0x06
#define NE_ISR	  0x07
#define NE_RSAR0  0x08
#define NE_RSAR1  0x09
#define NE_RBCR0  0x0a
#define NE_RBCR1  0x0b
#define NE_RCR	  0x0c
#define NE_TCR	  0x0d
#define NE_DCR	  0x0e
#define NE_IMR	  0x0f
/* page 1 */
#define NE_PAR0 0x01
#define NE_CURR 0x07
#define NE_MAR0 0x08

#define NE_CR_STP      0x01
#define NE_CR_STA      0x02
#define NE_CR_TXP      0x04
#define NE_CR_RD_READ  0x08
#define NE_CR_RD_WRITE 0x10
#define NE_CR_RD_ABORT 0x20
#define NE_CR_PAGE1    0x40

#define NE_ISR_PRX 0x01
#define NE_ISR_PTX 0x02
#define NE_ISR_RXE 0x04
#define NE_ISR_TXE 0x08
#define NE_ISR_OVW 0x10
#define NE_ISR_CNT 0x20
#define NE_ISR_RDC 0x40
#define NE_ISR_RST 0x80

#define NE_RCR_AB  0x04 /* accept broadcast */
#define NE_DCR_WTS 0x01 /* 16-bit transfers */

#define NE_TX_PAGE  0x40
#define NE_TX_PAGES 6
#define NE_RX_START (NE_TX_PAGE + NE_TX_PAGES)
#define NE_RX_STOP  0x80

struct ne_softc {
	struct ifnet  ifnet; /* first member */
	bus_space_t   space;
	spinlock_t    lock;
	unsigned int  vector;
	int	      tx_busy;
	unsigned char next_rx; /* next page to read */
};

static unsigned char ne_read(struct ne_softc* softc, int reg) {
	return bus_space_read8(&softc->space, reg);
}

static void ne_write(struct ne_softc* softc, int reg, unsigned char v) {
	bus_space_write8(&softc->space, reg, v);
}

static void ne_dma_read(struct ne_softc* softc, unsigned int addr, unsigned char* buf, int len) {
	int i;

	ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_ABORT);
	ne_write(softc, NE_RBCR0, len & 0xff);
	ne_write(softc, NE_RBCR1, len >> 8);
	ne_write(softc, NE_RSAR0, addr & 0xff);
	ne_write(softc, NE_RSAR1, addr >> 8);
	ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_READ);
	for(i = 0; i + 1 < len; i += 2) {
		unsigned short w = bus_space_read16(&softc->space, NE_DATA);
		buf[i]		 = w & 0xff;
		buf[i + 1]	 = w >> 8;
	}
	if(len & 1) {
		unsigned short w = bus_space_read16(&softc->space, NE_DATA);
		buf[len - 1]	 = w & 0xff;
	}
	ne_write(softc, NE_ISR, NE_ISR_RDC);
}

static void ne_dma_write(struct ne_softc* softc, unsigned int addr, const unsigned char* buf, int len) {
	int i;

	ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_ABORT);
	ne_write(softc, NE_RBCR0, len & 0xff);
	ne_write(softc, NE_RBCR1, len >> 8);
	ne_write(softc, NE_RSAR0, addr & 0xff);
	ne_write(softc, NE_RSAR1, addr >> 8);
	ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_WRITE);
	for(i = 0; i + 1 < len; i += 2) {
		bus_space_write16(&softc->space, NE_DATA, buf[i] | (buf[i + 1] << 8));
	}
	if(len & 1) {
		bus_space_write16(&softc->space, NE_DATA, buf[len - 1]);
	}
	ne_write(softc, NE_ISR, NE_ISR_RDC);
}

static void ne_start_locked(struct ne_softc* softc) {
	struct ifnet*	     ifp = &softc->ifnet;
	struct mbuf*	     m;
	static unsigned char frame[ETHER_MAX_LEN];
	int		     len;

	if(softc->tx_busy) return;
	m = if_dequeue(ifp);
	if(m == NULL) return;

	len = m->m_pkthdr.len;
	if(len > ETHER_MAX_LEN) len = ETHER_MAX_LEN;
	if(len < ETHER_MIN_LEN) {
		memset(frame + len, 0, ETHER_MIN_LEN - len);
		len = ETHER_MIN_LEN;
	}
	m_copydata(m, 0, m->m_pkthdr.len < len ? m->m_pkthdr.len : len, (char*)frame);
	m_freem(m);

	ne_dma_write(softc, NE_TX_PAGE << 8, frame, len);
	ne_write(softc, NE_TPSR, NE_TX_PAGE);
	ne_write(softc, NE_TBCR0, len & 0xff);
	ne_write(softc, NE_TBCR1, len >> 8);
	ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_ABORT | NE_CR_TXP);
	softc->tx_busy = 1;
	ifp->if_opackets++;
	ifp->if_obytes += len;
}

static int ne_output(struct ifnet* ifp, struct mbuf* m, struct sockaddr* dst, struct rtentry* rt) {
	struct ne_softc* softc = ifp->if_softc;
	intr_flags_t	 flags;
	int		 error;

	if(!(ifp->if_flags & IFF_UP)) {
		m_freem(m);
		return ENETDOWN;
	}
	error = if_enqueue(ifp, m);
	if(error != 0) {
		ifp->if_oerrors++;
		return error;
	}
	flags = spinlock_lock_irqsave(&softc->lock);
	ne_start_locked(softc);
	spinlock_unlock_irqrestore(&softc->lock, flags);
	return 0;
}

static void ne_start(struct ifnet* ifp) {
	struct ne_softc* softc = ifp->if_softc;
	intr_flags_t	 flags = spinlock_lock_irqsave(&softc->lock);
	ne_start_locked(softc);
	spinlock_unlock_irqrestore(&softc->lock, flags);
}

static struct mbuf* ne_rx(struct ne_softc* softc) {
	struct ifnet* ifp  = &softc->ifnet;
	struct mbuf*  list = NULL;
	struct mbuf** tail = &list;
	int	      guard;

	for(guard = 0; guard < 128; guard++) {
		unsigned char hdr[4];
		unsigned char curr;
		int	      len, page;

		ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_ABORT | NE_CR_PAGE1);
		curr = ne_read(softc, NE_CURR);
		ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_ABORT);
		if(curr == softc->next_rx) break;

		page = softc->next_rx;
		ne_dma_read(softc, page << 8, hdr, 4);
		/* hdr: status, next page, length lo/hi (incl. header;
		 * QEMU count excludes FCS, real FCS is trailing pad) */
		len = (hdr[2] | (hdr[3] << 8)) - 4;
		if(!(hdr[0] & 0x01) || len < ETHER_HDR_LEN || len > ETHER_MAX_LEN) {
			ifp->if_ierrors++;
			/* resync */
			softc->next_rx = curr;
			ne_write(softc, NE_BNRY, curr == NE_RX_START ? NE_RX_STOP - 1 : curr - 1);
			break;
		}

		{
			struct mbuf*	     m;
			static unsigned char buf[ETHER_MAX_LEN];
			int		     off, first;

			/* frame may wrap the ring */
			off   = (page << 8) + 4;
			first = (NE_RX_STOP << 8) - off;
			if(first >= len) {
				ne_dma_read(softc, off, buf, len);
			} else {
				ne_dma_read(softc, off, buf, first);
				ne_dma_read(softc, NE_RX_START << 8, buf + first, len - first);
			}

			MGETHDR(m, M_DONTWAIT, MT_DATA);
			if(m != NULL && len > MHLEN) MCLGET(m, M_DONTWAIT);
			if(m == NULL || (len > MHLEN && !(m->m_flags & M_EXT))) {
				if(m != NULL) m_freem(m);
				ifp->if_ierrors++;
			} else {
				memcpy(mtod(m, char*), buf, len);
				m->m_len	  = len;
				m->m_pkthdr.len	  = len;
				m->m_pkthdr.rcvif = ifp;
				m->m_nextpkt	  = NULL;
				*tail		  = m;
				tail		  = &m->m_nextpkt;
			}
		}

		softc->next_rx = hdr[1];
		ne_write(softc, NE_BNRY, hdr[1] == NE_RX_START ? NE_RX_STOP - 1 : hdr[1] - 1);
	}
	return list;
}

static void ne_intr(unsigned int vector, struct iregs* iregs, void* arg) {
	struct ne_softc* softc = ((struct device*)arg)->softc;
	struct ifnet*	 ifp   = &softc->ifnet;
	struct mbuf*	 list  = NULL;
	struct mbuf**	 tail  = &list;
	unsigned char	 isr;
	intr_flags_t	 flags;
	int		 guard;

	flags = spinlock_lock_irqsave(&softc->lock);
	for(guard = 0; guard < 256; guard++) {
		isr = ne_read(softc, NE_ISR);
		if(isr == 0) break;
		ne_write(softc, NE_ISR, isr & ~(NE_ISR_RST));
		if(isr & (NE_ISR_PTX | NE_ISR_TXE)) {
			if(isr & NE_ISR_TXE) ifp->if_oerrors++;
			softc->tx_busy = 0;
		}
		if(isr & (NE_ISR_PRX | NE_ISR_RXE | NE_ISR_OVW)) {
			struct mbuf* m;

			if(isr & NE_ISR_OVW) ifp->if_ierrors++;
			m = ne_rx(softc);
			if(m != NULL) {
				*tail = m;
				while(*tail != NULL) tail = &(*tail)->m_nextpkt;
			}
		}
		ne_start_locked(softc);
	}
	spinlock_unlock_irqrestore(&softc->lock, flags);

	while(list != NULL) {
		struct mbuf* m = list;
		list	       = m->m_nextpkt;
		m->m_nextpkt   = NULL;
		ether_input(ifp, m);
	}
}

static int ne_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int ne_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct ne_softc* softc;
	struct ifnet*	 ifp;
	unsigned char	 prom[32];
	int		 i, vector;
	paddr_t		 irq = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_IRQ], 9);

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;
	memset(softc, 0, sizeof(*softc));
	spinlock_init(&softc->lock);
	bus_space_init(&softc->space, args->locators);
	if(softc->space.port == DEVICE_LOCATOR_UNSET) {
		/* default ne2k_isa base */
		paddr_t loc[DEVICE_LOCATOR_COUNT];
		memset(loc, 0xff, sizeof(loc));
		loc[DEVICE_LOCATOR_PORT] = 0x300;
		bus_space_init(&softc->space, loc);
	}

	/* reset and wait for RST */
	ne_write(softc, NE_RESET, ne_read(softc, NE_RESET));
	for(i = 0; i < 100000; i++) {
		if(ne_read(softc, NE_ISR) & NE_ISR_RST) break;
	}
	ne_write(softc, NE_ISR, 0xff);
	ne_write(softc, NE_CR, NE_CR_STP | NE_CR_RD_ABORT);
	ne_write(softc, NE_DCR, 0x48 | NE_DCR_WTS);
	ne_write(softc, NE_RBCR0, 0);
	ne_write(softc, NE_RBCR1, 0);
	ne_write(softc, NE_RCR, 0x20); /* accept nothing yet */
	ne_write(softc, NE_TCR, 0x02); /* loopback mode for probe */
	ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_ABORT);

	/* signature at 14/15 */
	ne_dma_read(softc, 0, prom, 32);
	if(prom[28] != 0x57 || prom[30] != 0x57) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	vector = _intr_vector(irq);
	if(vector < 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}
	softc->vector = vector;

	ifp = &softc->ifnet;
	strcpy(ifp->if_name, "ne");
	ifp->if_unit	= self->unit;
	ifp->if_mtu	= ETHERMTU;
	ifp->if_flags	= IFF_UP | IFF_BROADCAST | IFF_RUNNING | IFF_MULTICAST;
	ifp->if_type	= IFT_ETHER;
	ifp->if_hdrlen	= ETHER_HDR_LEN;
	ifp->if_addrlen = ETHER_ADDR_LEN;
	ifp->if_output	= ne_output;
	ifp->if_start	= ne_start;
	ifp->if_softc	= softc;
	for(i = 0; i < 6; i++) ifp->if_enaddr[i] = prom[i * 2];

	ne_write(softc, NE_CR, NE_CR_STP | NE_CR_RD_ABORT | NE_CR_PAGE1);
	for(i = 0; i < 6; i++) ne_write(softc, NE_PAR0 + i, ifp->if_enaddr[i]);
	for(i = 0; i < 8; i++) ne_write(softc, NE_MAR0 + i, 0xff);
	ne_write(softc, NE_CURR, NE_RX_START + 1);
	ne_write(softc, NE_CR, NE_CR_STP | NE_CR_RD_ABORT);
	ne_write(softc, NE_PSTART, NE_RX_START);
	ne_write(softc, NE_PSTOP, NE_RX_STOP);
	ne_write(softc, NE_BNRY, NE_RX_START);
	softc->next_rx = NE_RX_START + 1;
	ne_write(softc, NE_RCR, NE_RCR_AB);
	ne_write(softc, NE_TCR, 0);
	ne_write(softc, NE_ISR, 0xff);
	ne_write(softc, NE_IMR, NE_ISR_PRX | NE_ISR_PTX | NE_ISR_RXE | NE_ISR_TXE | NE_ISR_OVW);
	ne_write(softc, NE_CR, NE_CR_STA | NE_CR_RD_ABORT);

	snprintf(self->desc, sizeof(self->desc), "NE2000 %02x:%02x:%02x:%02x:%02x:%02x irq %lld",
		 ifp->if_enaddr[0], ifp->if_enaddr[1], ifp->if_enaddr[2],
		 ifp->if_enaddr[3], ifp->if_enaddr[4], ifp->if_enaddr[5], (long long)irq);
	if_attach(ifp);
	return 0;
}

static void ne_enable_ints(struct device* self) {
	struct ne_softc* softc = self->softc;

	intr_register(softc->vector, ne_intr, self);
	intr_enable(softc->vector);
}

static void ne_detach(struct device* self) {
	struct ne_softc* softc = self->softc;

	free(softc);
}

struct device_driver ne_driver = {
    "ne",
    ne_match,
    ne_attach,
    ne_enable_ints,
    ne_detach,
    NULL};
