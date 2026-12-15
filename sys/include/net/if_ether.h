#ifndef __NET_IF_ETHER_H__
#define __NET_IF_ETHER_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <net/if.h>

#define ETHER_ADDR_LEN 6
#define ETHER_HDR_LEN  14
#define ETHER_MIN_LEN  60   /* without FCS */
#define ETHER_MAX_LEN  1514 /* without FCS */
#define ETHERMTU       1500

#define ETHERTYPE_IP   0x0800
#define ETHERTYPE_ARP  0x0806
#define ETHERTYPE_IPV6 0x86dd

struct ether_header {
	unsigned char  ether_dhost[ETHER_ADDR_LEN];
	unsigned char  ether_shost[ETHER_ADDR_LEN];
	unsigned short ether_type; /* network byte order */
};

struct mbuf;

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
typedef void (*ether_input_fn)(struct ifnet* ifp, struct mbuf* m);
int ether_register_input(unsigned short type, ether_input_fn fn);

void ether_input(struct ifnet* ifp, struct mbuf* m);

void		     ether_deliver(struct ifnet* ifp, unsigned short type, struct mbuf* m);
extern unsigned long ether_dropped; /* no handler / runt frames */

int ether_output(struct ifnet* ifp, struct mbuf* m, unsigned short type, const unsigned char* dhost);
#endif

__END_EXTERN_C__

#endif
