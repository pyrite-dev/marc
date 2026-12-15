#ifndef __NETINET_IP_VAR_H__
#define __NETINET_IP_VAR_H__

#include <sys/types.h>

struct mbuf;
struct ifnet;
struct inpcb;

#ifdef __KERNEL__
/* ip_output takes ownership of m always,  src 0 = choose */
int	       ip_output(struct mbuf* m, u_int32_t src, u_int32_t dst, int proto);
void	       ip_input(struct ifnet* ifp, struct mbuf* m);
void	       icmp_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst);
void	       tcp_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst);
void	       udp_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst);
void	       rip_input(struct mbuf* m, int iphlen, u_int32_t src, u_int32_t dst);
int	       udp_output(struct inpcb* inp, struct mbuf* m, u_int32_t dst, u_short dport);
unsigned short in_cksum(struct mbuf* m, int len);
unsigned short in_cksum_pseudo(struct mbuf* m, int len, u_int32_t src, u_int32_t dst, int proto);
#endif

#endif
