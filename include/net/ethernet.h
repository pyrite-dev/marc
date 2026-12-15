#ifndef __NET_ETHERNET_H__
#define __NET_ETHERNET_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define ETHER_ADDR_LEN 6

struct ether_addr {
	unsigned char ether_addr_octet[ETHER_ADDR_LEN];
};

__BEGIN_EXTERN_C__

char*		    ether_ntoa(const struct ether_addr* addr);
struct ether_addr*  ether_aton(const char* asc);

__END_EXTERN_C__

#endif
