#include <net/netdev.h>
#include <sys/errno.h>

#include "lwip_netif.h"

static struct netdev* netdev_list;

int netdev_register(struct netdev* dev) {
	int error;

	if(dev == NULL || dev->ops == NULL || dev->ops->send == NULL) return EINVAL;
	if(dev->name[0] == '\0') return EINVAL;

	error = lwip_netdev_attach(dev);
	if(error != 0) return error;

	dev->next   = netdev_list;
	netdev_list = dev;

	return 0;
}

void netdev_unregister(struct netdev* dev) {
	struct netdev** link;

	if(dev == NULL) return;

	for(link = &netdev_list; *link != NULL; link = &(*link)->next) {
		if(*link == dev) {
			*link = dev->next;
			break;
		}
	}

	dev->next = NULL;

	lwip_netdev_detach(dev);
}

void netdev_start(void) {
	lwip_netdev_start();
}

void netdev_poll_all(void) {
	struct netdev* dev;

	for(dev = netdev_list; dev != NULL; dev = dev->next) {
		if(dev->ops->poll != NULL) dev->ops->poll(dev);
	}
}

void netdev_input(struct netdev* dev, const void* data, size_t len) {
	lwip_netdev_input(dev, data, len);
}

int netdev_send(struct netdev* dev, const void* data, size_t len) {
	if(dev == NULL || dev->ops == NULL || dev->ops->send == NULL) return EINVAL;

	return dev->ops->send(dev, data, len);
}
