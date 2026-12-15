#ifndef __ARPA_INET_H__
#define __ARPA_INET_H__

#include <sys/cdefs.h>
#include <netinet/in.h>

__BEGIN_EXTERN_C__

u_int32_t inet_addr(const char* cp);
int	  inet_aton(const char* cp, struct in_addr* addr);
char*	  inet_ntoa(struct in_addr in);
u_int32_t inet_network(const char* cp);
struct in_addr inet_makeaddr(u_int32_t net, u_int32_t host);
u_int32_t inet_lnaof(struct in_addr in);
u_int32_t inet_netof(struct in_addr in);

__END_EXTERN_C__

#endif
