#include <netdb.h>
#include <arpa/inet.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "dns.h"

int h_errno;

#define MAXALIASES 8
#define MAXADDRS   8

static struct hostent host;
static char	      h_name[256];
static char*	      h_aliases[MAXALIASES + 1];
static char	      alias_buf[512];
static struct in_addr h_addrs[MAXADDRS];
static char*	      h_addr_list[MAXADDRS + 1];

static void host_reset(void) {
	int i;

	host.h_name	 = h_name;
	host.h_aliases	 = h_aliases;
	host.h_addrtype	 = AF_INET;
	host.h_length	 = 4;
	host.h_addr_list = h_addr_list;
	for(i = 0; i <= MAXALIASES; i++) h_aliases[i] = NULL;
	for(i = 0; i <= MAXADDRS; i++) h_addr_list[i] = NULL;
}

static int hosts_line(char* line, const char* want_name, const struct in_addr* want_addr) {
	char*	       p = line;
	char*	       tok[16];
	int	       ntok = 0;
	struct in_addr addr;
	int	       i, match;

	while(*p != '\0' && ntok < 16) {
		while(*p != '\0' && isspace((unsigned char)*p)) p++;
		if(*p == '\0' || *p == '#') break;
		tok[ntok++] = p;
		while(*p != '\0' && !isspace((unsigned char)*p)) p++;
		if(*p != '\0') *p++ = '\0';
	}
	if(ntok < 2) return 0;
	if(!inet_aton(tok[0], &addr)) return 0;

	match = 0;
	if(want_addr != NULL) {
		if(addr.s_addr == want_addr->s_addr) match = 1;
	} else {
		for(i = 1; i < ntok; i++) {
			if(strcasecmp(tok[i], want_name) == 0) match = 1;
		}
	}
	if(!match) return 0;

	host_reset();
	strncpy(h_name, tok[1], sizeof(h_name) - 1);
	h_name[sizeof(h_name) - 1] = '\0';
	{
		char* ap = alias_buf;
		int   na = 0;

		for(i = 2; i < ntok && na < MAXALIASES; i++) {
			size_t l = strlen(tok[i]) + 1;

			if(ap + l > alias_buf + sizeof(alias_buf)) break;
			memcpy(ap, tok[i], l);
			h_aliases[na++] = ap;
			ap += l;
		}
	}
	h_addrs[0]     = addr;
	h_addr_list[0] = (char*)&h_addrs[0];
	return 1;
}

static struct hostent* hosts_lookup(const char* want_name, const struct in_addr* want_addr) {
	FILE* fp;
	char  line[512];

	fp = fopen("/etc/hosts", "r");
	if(fp == NULL) return NULL;
	while(fgets(line, sizeof(line), fp) != NULL) {
		if(hosts_line(line, want_name, want_addr)) {
			fclose(fp);
			return &host;
		}
	}
	fclose(fp);
	return NULL;
}

static struct hostent* host_from_dns(const char* name) {
	struct in_addr addrs[MAXADDRS];
	char	       canon[DNS_NAME_MAX];
	int	       count = 0;
	int	       err;
	int	       i;

	canon[0] = '\0';

	err = dns_resolve_name(name, addrs, MAXADDRS, &count, canon, sizeof(canon));
	if(err != 0) {
		h_errno = err;
		return NULL;
	}
	if(count <= 0) {
		h_errno = NO_DATA;
		return NULL;
	}

	if(count > MAXADDRS) count = MAXADDRS;

	host_reset();
	strncpy(h_name, canon[0] != '\0' ? canon : name, sizeof(h_name) - 1);
	h_name[sizeof(h_name) - 1] = '\0';

	for(i = 0; i < count; i++) {
		h_addrs[i]     = addrs[i];
		h_addr_list[i] = (char*)&h_addrs[i];
	}

	return &host;
}

struct hostent* gethostbyname(const char* name) {
	struct in_addr	addr;
	struct hostent* hp;

	if(name == NULL || name[0] == '\0') {
		h_errno = HOST_NOT_FOUND;
		return NULL;
	}
	if(inet_aton(name, &addr)) {
		host_reset();
		strncpy(h_name, name, sizeof(h_name) - 1);
		h_addrs[0]     = addr;
		h_addr_list[0] = (char*)&h_addrs[0];
		return &host;
	}
	hp = hosts_lookup(name, NULL);
	if(hp != NULL) return hp;
	return host_from_dns(name);
}

struct hostent* gethostbyaddr(const void* addr, socklen_t len, int type) {
	struct hostent* hp;
	struct in_addr	in;

	if(type != AF_INET || len < 4 || addr == NULL) {
		h_errno = NO_DATA;
		return NULL;
	}
	hp = hosts_lookup(NULL, (const struct in_addr*)addr);
	if(hp != NULL) return hp;

	memcpy(&in, addr, sizeof(in));

	{
		char namebuf[DNS_NAME_MAX];

		if(dns_resolve_addr(&in, namebuf, sizeof(namebuf)) == 0) {
			host_reset();
			strncpy(h_name, namebuf, sizeof(h_name) - 1);
			h_name[sizeof(h_name) - 1] = '\0';
			h_addrs[0]		   = in;
			h_addr_list[0]		   = (char*)&h_addrs[0];
			return &host;
		}
	}

	/* numeric fallback, as BSD does with files */
	host_reset();
	strncpy(h_name, inet_ntoa(in), sizeof(h_name) - 1);
	h_name[sizeof(h_name) - 1] = '\0';
	h_addrs[0]		   = in;
	h_addr_list[0]		   = (char*)&h_addrs[0];
	return &host;
}

const char* hstrerror(int err) {
	switch(err) {
	case HOST_NOT_FOUND:
		return "Unknown host";
	case TRY_AGAIN:
		return "Host name lookup failure";
	case NO_RECOVERY:
		return "Unknown server error";
	case NO_DATA:
		return "No address associated with name";
	default:
		return "Unknown resolver error";
	}
}
