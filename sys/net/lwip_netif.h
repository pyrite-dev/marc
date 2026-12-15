#ifndef __SYS_NET_LWIP_NETIF_H__
#define __SYS_NET_LWIP_NETIF_H__

#include <sys/types.h>
#include <net/netdev.h>

#ifdef __KERNEL__

__BEGIN_EXTERN_C__

int  lwip_netdev_attach(struct netdev* dev);
void lwip_netdev_detach(struct netdev* dev);
void lwip_netdev_start(void);
void lwip_netdev_input(struct netdev* dev, const void* data, size_t len);

__END_EXTERN_C__

#endif

#endif
