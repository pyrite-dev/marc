#ifndef __NET_IF_ARP_H__
#define __NET_IF_ARP_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>

#define ARPHRD_ETHER 1

#define ARPOP_REQUEST 1
#define ARPOP_REPLY   2

/* arp_flags */
#define ATF_INUSE 0x01 /* entry in use */
#define ATF_COM	  0x02 /* completed entry (ha valid) */
#define ATF_PERM  0x04 /* permanent entry */
#define ATF_PUBL  0x08 /* publish entry (proxy) */

struct arpreq {
	struct sockaddr arp_pa;	 /* protocol address */
	struct sockaddr arp_ha;	 /* hardware address */
	int		arp_flags;
	char		arp_dev[IFNAMSIZ];
};

#define SIOCGARP _IOWR('i', 30, struct arpreq)
#define SIOCSARP _IOW('i', 31, struct arpreq)
#define SIOCDARP _IOW('i', 32, struct arpreq)

#endif
