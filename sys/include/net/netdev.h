#ifndef __NET_NETDEV_H__
#define __NET_NETDEV_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#include <stddef.h>

#define NETDEV_NAME_LEN	   16
#define NETDEV_HWADDR_LEN  6

#ifdef __KERNEL__

struct netdev;

struct netdev_ops {
	int (*send)(struct netdev* dev, const void* data, size_t len);
	void (*poll)(struct netdev* dev);
};

struct netdev {
	char name[NETDEV_NAME_LEN];
	unsigned int unit;

	unsigned char hwaddr[NETDEV_HWADDR_LEN];
	unsigned int  hwaddr_len;
	unsigned int  mtu;

	const struct netdev_ops* ops;

	void* softc;
	void* stack;

	struct netdev* next;
};

__BEGIN_EXTERN_C__

int  netdev_register(struct netdev* dev);
void netdev_unregister(struct netdev* dev);

void netdev_start(void);
void netdev_poll_all(void);

void netdev_input(struct netdev* dev, const void* data, size_t len);
int  netdev_send(struct netdev* dev, const void* data, size_t len);

__END_EXTERN_C__

#endif

#endif
