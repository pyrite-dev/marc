#include <net/netdev.h>
#include <sys/errno.h>

#include <lwip/etharp.h>
#include <lwip/ip4_addr.h>
#include <lwip/netif.h>
#include <lwip/pbuf.h>
#include <netif/ethernet.h>

#include "lwip_glue.h"
#include "lwip_netif.h"

#include <stdlib.h>
#include <string.h>

#define LWIP_TX_MAX 1600

struct lwip_netdev {
	struct netdev* dev;
	struct netif   netif;
	unsigned char  txbuf[LWIP_TX_MAX];
};

static err_t lwip_linkoutput(struct netif* netif, struct pbuf* p) {
	struct lwip_netdev* lnd = netif->state;
	u16_t		    len = p->tot_len;
	int		    error;

	if(lnd == NULL || lnd->dev == NULL) return ERR_IF;
	if(len > sizeof(lnd->txbuf)) return ERR_MEM;
	if(pbuf_copy_partial(p, lnd->txbuf, len, 0) != len) return ERR_IF;

	error = netdev_send(lnd->dev, lnd->txbuf, len);

	return error == 0 ? ERR_OK : ERR_IF;
}

static err_t lwip_netif_init(struct netif* netif) {
	struct lwip_netdev* lnd = netif->state;
	struct netdev*	    dev;
	unsigned int	    hwaddr_len;

	if(lnd == NULL || lnd->dev == NULL) return ERR_IF;

	dev = lnd->dev;

	netif->name[0] = dev->name[0] != '\0' ? dev->name[0] : 'e';
	netif->name[1] = dev->name[1] != '\0' ? dev->name[1] : netif->name[0];
	netif->num     = (u8_t)dev->unit;

	netif->output	  = etharp_output;
	netif->linkoutput = lwip_linkoutput;
	netif->mtu	  = (u16_t)(dev->mtu != 0 ? dev->mtu : 1500);

	hwaddr_len = dev->hwaddr_len != 0 ? dev->hwaddr_len : NETDEV_HWADDR_LEN;
	if(hwaddr_len > NETIF_MAX_HWADDR_LEN) hwaddr_len = NETIF_MAX_HWADDR_LEN;

	netif->hwaddr_len = (u8_t)hwaddr_len;
	memcpy(netif->hwaddr, dev->hwaddr, hwaddr_len);

	netif->flags = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP | NETIF_FLAG_LINK_UP;

	return ERR_OK;
}

int lwip_netdev_attach(struct netdev* dev) {
	struct lwip_netdev* lnd;
	ip_addr_t	    ip;
	ip_addr_t	    mask;
	ip_addr_t	    gw;
	int		    error;

	if(dev == NULL) return EINVAL;

	error = net_lwip_init();
	if(error != 0) return error;

	lnd = malloc(sizeof(*lnd));
	if(lnd == NULL) return ENOMEM;

	memset(lnd, 0, sizeof(*lnd));
	lnd->dev = dev;

	/* Default configuration for QEMU user networking. */
	IP4_ADDR(&ip, 10, 0, 2, 15);
	IP4_ADDR(&mask, 255, 255, 255, 0);
	IP4_ADDR(&gw, 10, 0, 2, 2);

	net_lwip_lock();

	if(netif_add(&lnd->netif, &ip, &mask, &gw, lnd, lwip_netif_init, ethernet_input) == NULL) {
		net_lwip_unlock();
		free(lnd);
		return ENOMEM;
	}

	lnd->netif.num = (u8_t)dev->unit;

	if(netif_default == NULL) netif_set_default(&lnd->netif);

	netif_set_up(&lnd->netif);

	net_lwip_unlock();

	dev->stack = lnd;

	return 0;
}

void lwip_netdev_detach(struct netdev* dev) {
	struct lwip_netdev* lnd;

	if(dev == NULL || dev->stack == NULL) return;

	lnd	    = dev->stack;
	dev->stack = NULL;

	net_lwip_lock();

	if(netif_default == &lnd->netif) netif_set_default(NULL);

	netif_remove(&lnd->netif);

	net_lwip_unlock();

	free(lnd);
}

void lwip_netdev_start(void) {
	net_lwip_start();
}

void lwip_netdev_input(struct netdev* dev, const void* data, size_t len) {
	struct lwip_netdev* lnd;
	struct pbuf*	    p;

	if(dev == NULL || dev->stack == NULL || data == NULL || len == 0) return;
	if(len > 0xffff) return;

	lnd = dev->stack;

	p = pbuf_alloc(PBUF_RAW, (u16_t)len, PBUF_POOL);
	if(p == NULL) return;

	if(pbuf_take(p, data, (u16_t)len) != ERR_OK) {
		pbuf_free(p);
		return;
	}

	if(lnd->netif.input(p, &lnd->netif) != ERR_OK) pbuf_free(p);
}
