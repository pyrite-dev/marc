#ifndef __LIBC_NET_DNS_H__
#define __LIBC_NET_DNS_H__

#include <sys/types.h>
#include <netinet/in.h>

#define DNS_MAX_ADDRS 8
#define DNS_NAME_MAX  256

int dns_resolve_name(const char* name, struct in_addr* addrs, int max_addrs, int* addr_count,
		     char* canon, size_t canon_len);
int dns_resolve_addr(const struct in_addr* addr, char* name, size_t name_len);

#endif
