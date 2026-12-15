#ifndef __NET_IF_ETHER_VAR_H__
#define __NET_IF_ETHER_VAR_H__

#include <sys/types.h>

struct ifnet;
struct mbuf;

int  arp_resolve(struct ifnet* ifp, u_int32_t dst, struct mbuf* m, unsigned char* mac);
void arp_input(struct ifnet* ifp, struct mbuf* m);

int arp_get(u_int32_t addr, struct ifnet* ifp, int index, u_int32_t* out_addr, unsigned char* mac, int* flags, struct ifnet** out_ifp);
int arp_set(u_int32_t addr, const unsigned char* mac, struct ifnet* ifp, int perm);
int arp_delete(u_int32_t addr, struct ifnet* ifp);

#endif
