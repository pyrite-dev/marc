#include <sys/device.h>
#include <sys/bus.h>
#include <sys/spinlock.h>
#include <sys/errno.h>

#include <net/netdev.h>

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* DP8390/NE2000 registers */
#define NE_CR	    0x00
#define NE_PSTART   0x01
#define NE_PSTOP    0x02
#define NE_BNRY	    0x03
#define NE_TPSR	    0x04
#define NE_TBCR0    0x05
#define NE_TBCR1    0x06
#define NE_ISR	    0x07
#define NE_RSAR0    0x08
#define NE_RSAR1    0x09
#define NE_RBCR0    0x0a
#define NE_RBCR1    0x0b
#define NE_RCR	    0x0c
#define NE_TCR	    0x0d
#define NE_DCR	    0x0e
#define NE_IMR	    0x0f
#define NE_DATA	    0x10
#define NE_RESET    0x1f

/* page 1 */
#define NE_PAR0	    0x01
#define NE_CURR	    0x07
#define NE_MAR0	    0x08

/* command register */
#define NE_CR_STP   0x01
#define NE_CR_STA   0x02
#define NE_CR_TXP   0x04
#define NE_CR_RD0   0x08
#define NE_CR_RD1   0x10
#define NE_CR_RD2   0x20
#define NE_CR_PAGE1 0x40

/* interrupt status */
#define NE_ISR_PTX  0x02
#define NE_ISR_TXE  0x08
#define NE_ISR_RDC  0x40
#define NE_ISR_RST  0x80

/* data configuration */
#define NE_DCR_WTS  0x01
#define NE_DCR_LS   0x08
#define NE_DCR_FT1  0x40

/* receive configuration */
#define NE_RCR_AB   0x04
#define NE_RCR_AM   0x08

#define NE_TX_PAGE  0x40
#define NE_TX_ADDR  (NE_TX_PAGE << 8)
#define NE_RX_START 0x46
#define NE_RX_STOP  0x80

#define NE_FRAME_MAX 1600

struct ne_softc {
	bus_space_t space;
	spinlock_t  lock;

	struct netdev netdev;

	unsigned char mac[6];
	unsigned char txbuf[NE_FRAME_MAX];
	unsigned char rxbuf[NE_FRAME_MAX];

	unsigned int next_packet;

	int vector;
};

static unsigned char ne_read8(struct ne_softc* softc, unsigned int reg) {
	return bus_space_read8(&softc->space, reg);
}

static void ne_write8(struct ne_softc* softc, unsigned int reg, unsigned int value) {
	bus_space_write8(&softc->space, reg, (unsigned char)value);
}

static unsigned short ne_read16(struct ne_softc* softc, unsigned int reg) {
	return bus_space_read16(&softc->space, reg);
}

static void ne_write16(struct ne_softc* softc, unsigned int reg, unsigned int value) {
	bus_space_write16(&softc->space, reg, (unsigned short)value);
}

static void ne_delay(unsigned int usec) {
	volatile unsigned int i;

	/* This is only used during probe/reset. */
	for(i = 0; i < usec * 10; i++);
}

static void ne_readmem(struct ne_softc* softc, unsigned int addr, void* data, unsigned int len) {
	unsigned short* out = data;
	unsigned int	i;

	if(len & 1) len++;

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STA);
	ne_write8(softc, NE_RBCR0, len);
	ne_write8(softc, NE_RBCR1, len >> 8);
	ne_write8(softc, NE_RSAR0, addr);
	ne_write8(softc, NE_RSAR1, addr >> 8);
	ne_write8(softc, NE_CR, NE_CR_RD0 | NE_CR_STA);

	for(i = 0; i < len / 2; i++) out[i] = ne_read16(softc, NE_DATA);
}

static int ne_writemem(struct ne_softc* softc, unsigned int addr, const void* data, unsigned int len) {
	const unsigned short* in = data;
	unsigned int	      i;
	unsigned int	      wait = 10000;

	if(len & 1) len++;

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STA);
	ne_write8(softc, NE_ISR, NE_ISR_RDC);
	ne_write8(softc, NE_RBCR0, len);
	ne_write8(softc, NE_RBCR1, len >> 8);
	ne_write8(softc, NE_RSAR0, addr);
	ne_write8(softc, NE_RSAR1, addr >> 8);
	ne_write8(softc, NE_CR, NE_CR_RD1 | NE_CR_STA);

	for(i = 0; i < len / 2; i++) ne_write16(softc, NE_DATA, in[i]);

	while(!(ne_read8(softc, NE_ISR) & NE_ISR_RDC) && --wait) ne_delay(1);

	return wait == 0 ? -1 : 0;
}

static int ne_reset(struct ne_softc* softc) {
	(void)bus_space_read8(&softc->space, NE_RESET);
	ne_delay(500);

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STP);
	ne_delay(100);
	ne_write8(softc, NE_ISR, 0xff);
	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STP);
	ne_delay(100);

	return 0;
}

static int ne_probe(struct ne_softc* softc) {
	unsigned char	buf[32];
	unsigned char	mac[6];
	int		i;

	ne_reset(softc);

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STP);
	ne_write8(softc, NE_DCR, NE_DCR_FT1 | NE_DCR_LS | NE_DCR_WTS);
	ne_write8(softc, NE_RBCR0, 0);
	ne_write8(softc, NE_RBCR1, 0);

	memset(buf, 0, sizeof(buf));
	ne_readmem(softc, 0, buf, sizeof(buf));

	for(i = 0; i < 6; i++) mac[i] = buf[i * 2];

	if(mac[0] == 0xff && mac[1] == 0xff && mac[2] == 0xff && mac[3] == 0xff && mac[4] == 0xff && mac[5] == 0xff) return -1;
	if(mac[0] == 0 && mac[1] == 0 && mac[2] == 0 && mac[3] == 0 && mac[4] == 0 && mac[5] == 0) return -1;

	memcpy(softc->mac, mac, sizeof(mac));

	return 0;
}

static int ne_init(struct ne_softc* softc) {
	int i;

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STP);
	ne_write8(softc, NE_DCR, NE_DCR_FT1 | NE_DCR_LS | NE_DCR_WTS);
	ne_write8(softc, NE_RBCR0, 0);
	ne_write8(softc, NE_RBCR1, 0);
	ne_write8(softc, NE_RCR, 0x20);
	ne_write8(softc, NE_TCR, 0x02);
	ne_write8(softc, NE_PSTART, NE_RX_START);
	ne_write8(softc, NE_PSTOP, NE_RX_STOP);
	ne_write8(softc, NE_BNRY, NE_RX_START);
	ne_write8(softc, NE_IMR, 0);
	ne_write8(softc, NE_ISR, 0xff);

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_PAGE1 | NE_CR_STA);
	for(i = 0; i < 6; i++) ne_write8(softc, NE_PAR0 + i, softc->mac[i]);
	for(i = 0; i < 8; i++) ne_write8(softc, NE_MAR0 + i, 0xff);
	ne_write8(softc, NE_CURR, NE_RX_START + 1);

	softc->next_packet = NE_RX_START + 1;

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STA);
	ne_write8(softc, NE_RCR, NE_RCR_AB | NE_RCR_AM);
	ne_write8(softc, NE_TCR, 0);
	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STA);

	return 0;
}

static int ne_netdev_send(struct netdev* dev, const void* data, size_t len) {
	struct ne_softc* softc = dev->softc;
	unsigned int	 flen;
	unsigned int	 wait = 100000;
	intr_flags_t	 flags;

	if(len < 14 || len > 1514) return EINVAL;

	flen = (unsigned int)len;
	memcpy(softc->txbuf, data, flen);
	if(flen & 1) softc->txbuf[flen++] = 0;

	flags = spinlock_lock_irqsave(&softc->lock);

	if(ne_writemem(softc, NE_TX_ADDR, softc->txbuf, flen) != 0) {
		spinlock_unlock_irqrestore(&softc->lock, flags);
		return EIO;
	}

	ne_write8(softc, NE_TPSR, NE_TX_PAGE);
	ne_write8(softc, NE_TBCR0, flen & 0xff);
	ne_write8(softc, NE_TBCR1, (flen >> 8) & 0xff);
	ne_write8(softc, NE_ISR, NE_ISR_PTX | NE_ISR_TXE);
	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_TXP | NE_CR_STA);

	while(!(ne_read8(softc, NE_ISR) & (NE_ISR_PTX | NE_ISR_TXE)) && --wait) ne_delay(1);

	ne_write8(softc, NE_ISR, NE_ISR_PTX | NE_ISR_TXE);

	spinlock_unlock_irqrestore(&softc->lock, flags);

	return wait == 0 ? EIO : 0;
}

static void ne_input(struct ne_softc* softc, unsigned char* frame, unsigned int len) {
	if(len < 14 || len > 1514) return;

	netdev_input(&softc->netdev, frame, len);
}

static void ne_netdev_poll(struct netdev* dev) {
	struct ne_softc* softc = dev->softc;
	unsigned char curr;
	unsigned int  guard = 0;

	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_PAGE1 | NE_CR_STA);
	curr = ne_read8(softc, NE_CURR);
	ne_write8(softc, NE_CR, NE_CR_RD2 | NE_CR_STA);

	while(softc->next_packet != curr && guard++ < 64) {
		unsigned char hdr[4];
		unsigned int  len;
		unsigned int  next;
		unsigned int  addr = softc->next_packet << 8;

		ne_readmem(softc, addr, hdr, sizeof(hdr));

		len  = (unsigned int)hdr[2] | ((unsigned int)hdr[3] << 8);
		next = hdr[1];

		if(len < 4 + 14 || len > 4 + 1514 || next < NE_RX_START || next >= NE_RX_STOP) {
			/* Ring is corrupted; restart the receiver. */
			ne_init(softc);
			return;
		}

		ne_readmem(softc, addr + 4, softc->rxbuf, len - 4);
		ne_input(softc, softc->rxbuf, len - 4);

		softc->next_packet = next;

		ne_write8(softc, NE_BNRY, (next == NE_RX_START ? NE_RX_STOP - 1 : next - 1));
	}
}

static const struct netdev_ops ne_netdev_ops = {ne_netdev_send, ne_netdev_poll};

static int ne_match(struct device* parent, struct device_attach_args* args) {
	(void)parent;
	(void)args;

	return 1;
}

static int ne_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct ne_softc* softc;

	(void)parent;

	softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	bus_space_init(&softc->space, args->locators);
	spinlock_init(&softc->lock);

	if(ne_probe(softc) != 0) {
		free(softc);
		return -1;
	}

	ne_init(softc);

	softc->vector = -1;

	strncpy(softc->netdev.name, "ne", sizeof(softc->netdev.name) - 1);
	softc->netdev.unit	 = self->unit;
	softc->netdev.mtu	 = 1500;
	softc->netdev.hwaddr_len = 6;
	memcpy(softc->netdev.hwaddr, softc->mac, 6);
	softc->netdev.ops	 = &ne_netdev_ops;
	softc->netdev.softc	 = softc;

	if(netdev_register(&softc->netdev) != 0) {
		free(softc);
		return -1;
	}

	snprintf(self->desc, sizeof(self->desc), "NE2000 Ethernet, address %02x:%02x:%02x:%02x:%02x:%02x",
		 softc->mac[0], softc->mac[1], softc->mac[2], softc->mac[3], softc->mac[4], softc->mac[5]);

	self->softc = softc;

	return 0;
}

static void ne_enable_ints(struct device* self) {
	(void)self;

	netdev_start();
}

static void ne_detach(struct device* self) {
	struct ne_softc* softc = self->softc;

	if(softc == NULL) return;

	netdev_unregister(&softc->netdev);

	free(softc);
}

struct device_driver ne_driver = {
    "ne",
    ne_match,
    ne_attach,
    ne_enable_ints,
    ne_detach,
    NULL};
