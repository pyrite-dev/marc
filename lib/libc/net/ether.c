#include <net/ethernet.h>

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char* ether_ntoa(const struct ether_addr* addr) {
	static char	     buf[18];
	const unsigned char* a = addr->ether_addr_octet;

	snprintf(buf, sizeof(buf), "%02x:%02x:%02x:%02x:%02x:%02x",
		 a[0], a[1], a[2], a[3], a[4], a[5]);
	return buf;
}

struct ether_addr* ether_aton(const char* asc) {
	static struct ether_addr addr;
	const char*		 p = asc;
	int			 i;

	if(asc == NULL) return NULL;
	for(i = 0; i < ETHER_ADDR_LEN; i++) {
		char* end;
		long  v;

		if(!isxdigit((unsigned char)*p)) return NULL;
		v = strtol(p, &end, 16);
		if(v < 0 || v > 255 || end == p) return NULL;
		addr.ether_addr_octet[i] = (unsigned char)v;
		p			 = end;
		if(i < ETHER_ADDR_LEN - 1) {
			if(*p != ':' && *p != '-') return NULL;
			p++;
		}
	}
	if(*p != '\0') return NULL;
	return &addr;
}
