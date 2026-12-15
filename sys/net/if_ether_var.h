#ifndef __NET_IF_ETHER_VAR_H__
#define __NET_IF_ETHER_VAR_H__

#include <sys/types.h>

struct ifnet;
struct mbuf;

int  arp_resolve(struct ifnet* ifp, u_int32_t dst, struct mbuf* m, unsigned char* mac);
void arp_input(struct ifnet* ifp, struct mbuf* m);

#endif
