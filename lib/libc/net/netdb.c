#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "dns.h"

#define HOST_MAX_ADDRS 8

int h_errno;

static struct hostent  host;
static struct netent   net;
static struct protoent proto;
static struct servent  serv;
static char	       host_name[256];
static char	       host_addr[HOST_MAX_ADDRS][4];
static char*	       host_aliases[1];
static char*	       host_addrs[HOST_MAX_ADDRS + 1];
static char	       net_name[64];
static char*	       net_aliases[1];
static char*	       proto_aliases[1];
static char*	       serv_aliases[1];

static int host_lookup(const char* name, struct in_addr* addr) {
	FILE* fp;
	char  line[256];
	char  hostname[128];
	char  addrstr[64];

	if(name == NULL) return 0;

	if(inet_aton(name, addr)) return 1;

	fp = fopen("/etc/hosts", "r");
	if(fp == NULL) return 0;

	while(fgets(line, sizeof(line), fp) != NULL) {
		if(sscanf(line, "%63s %127s", addrstr, hostname) != 2) continue;
		if(strcasecmp(hostname, name) != 0) continue;

		if(inet_aton(addrstr, addr)) {
			fclose(fp);
			return 1;
		}
	}

	fclose(fp);

	return 0;
}

struct hostent* gethostbyname(const char* name) {
	struct in_addr addrs[HOST_MAX_ADDRS];
	struct in_addr addr;
	char	       canon[DNS_NAME_MAX];
	char	       hname[256];
	int	       count = 0;
	int	       err;
	int	       i;

	if(name == NULL || *name == '\0') {
		h_errno = HOST_NOT_FOUND;
		return NULL;
	}

	canon[0] = '\0';

	if(host_lookup(name, &addr)) {
		addrs[0] = addr;
		count	 = 1;
		strncpy(hname, name, sizeof(hname) - 1);
		hname[sizeof(hname) - 1] = '\0';
	} else {
		err = dns_resolve_name(name, addrs, HOST_MAX_ADDRS, &count, canon, sizeof(canon));
		if(err != 0) {
			h_errno = err;
			return NULL;
		}
		if(count <= 0) {
			h_errno = NO_DATA;
			return NULL;
		}
		strncpy(hname, canon[0] != '\0' ? canon : name, sizeof(hname) - 1);
		hname[sizeof(hname) - 1] = '\0';
	}

	strncpy(host_name, hname, sizeof(host_name) - 1);
	host_name[sizeof(host_name) - 1] = '\0';

	if(count > HOST_MAX_ADDRS) count = HOST_MAX_ADDRS;
	for(i = 0; i < count; i++) {
		memcpy(host_addr[i], &addrs[i], 4);
		host_addrs[i] = host_addr[i];
	}
	host_addrs[count] = NULL;

	host_aliases[0] = NULL;

	host.h_name	 = host_name;
	host.h_aliases	 = host_aliases;
	host.h_addrtype	 = AF_INET;
	host.h_length	 = 4;
	host.h_addr_list = host_addrs;

	return &host;
}

struct hostent* gethostbyaddr(const void* addr, int len, int type) {
	FILE*	      fp;
	char	      line[256];
	char	      hostname[128];
	char	      addrstr[64];
	struct in_addr in;

	(void)len;

	if(type != AF_INET || addr == NULL) {
		h_errno = NO_RECOVERY;
		return NULL;
	}

	memcpy(&in, addr, sizeof(in));

	fp = fopen("/etc/hosts", "r");
	if(fp != NULL) {
		while(fgets(line, sizeof(line), fp) != NULL) {
			struct in_addr tmp;

			if(sscanf(line, "%63s %127s", addrstr, hostname) != 2) continue;
			if(!inet_aton(addrstr, &tmp)) continue;
			if(tmp.s_addr != in.s_addr) continue;

			fclose(fp);

			return gethostbyname(hostname);
		}

		fclose(fp);
	}

	{
		char namebuf[DNS_NAME_MAX];
		int  err = dns_resolve_addr(&in, namebuf, sizeof(namebuf));

		if(err == 0) {
			strncpy(host_name, namebuf, sizeof(host_name) - 1);
			host_name[sizeof(host_name) - 1] = '\0';
			memcpy(host_addr[0], &in, 4);
			host_aliases[0] = NULL;
			host_addrs[0]	= host_addr[0];
			host_addrs[1]	= NULL;
			host.h_name	= host_name;
			host.h_aliases	= host_aliases;
			host.h_addrtype = AF_INET;
			host.h_length	= 4;
			host.h_addr_list = host_addrs;

			return &host;
		}
	}

	{
		char* p = inet_ntoa(in);

		strncpy(host_name, p, sizeof(host_name) - 1);
		host_name[sizeof(host_name) - 1] = '\0';
	}

	memcpy(host_addr[0], &in, 4);
	host_aliases[0] = NULL;
	host_addrs[0]	= host_addr[0];
	host_addrs[1]	= NULL;
	host.h_name	= host_name;
	host.h_aliases	= host_aliases;
	host.h_addrtype = AF_INET;
	host.h_length	= 4;
	host.h_addr_list = host_addrs;

	return &host;
}

struct netent* getnetbyname(const char* name) {
	FILE* fp;
	char  line[256];
	char  netname[64];
	char  netnum[64];

	fp = fopen("/etc/networks", "r");
	if(fp == NULL) {
		h_errno = HOST_NOT_FOUND;
		return NULL;
	}

	while(fgets(line, sizeof(line), fp) != NULL) {
		if(sscanf(line, "%63s %63s", netname, netnum) != 2) continue;
		if(strcmp(netname, name) != 0) continue;

		fclose(fp);

		strncpy(net_name, netname, sizeof(net_name) - 1);
		net_name[sizeof(net_name) - 1] = '\0';
		net_aliases[0]		       = NULL;
		net.n_name		       = net_name;
		net.n_aliases		       = net_aliases;
		net.n_addrtype		       = AF_INET;
		net.n_net		       = inet_network(netnum);

		return &net;
	}

	fclose(fp);

	h_errno = HOST_NOT_FOUND;

	return NULL;
}

struct netent* getnetbyaddr(u_long netnum, int type) {
	FILE* fp;
	char  line[256];
	char  netname[64];
	char  netnumstr[64];

	if(type != AF_INET) {
		h_errno = NO_RECOVERY;
		return NULL;
	}

	fp = fopen("/etc/networks", "r");
	if(fp == NULL) {
		h_errno = HOST_NOT_FOUND;
		return NULL;
	}

	while(fgets(line, sizeof(line), fp) != NULL) {
		if(sscanf(line, "%63s %63s", netname, netnumstr) != 2) continue;
		if(inet_network(netnumstr) != netnum) continue;

		fclose(fp);

		strncpy(net_name, netname, sizeof(net_name) - 1);
		net_name[sizeof(net_name) - 1] = '\0';
		net_aliases[0]		       = NULL;
		net.n_name		       = net_name;
		net.n_aliases		       = net_aliases;
		net.n_addrtype		       = AF_INET;
		net.n_net		       = netnum;

		return &net;
	}

	fclose(fp);

	h_errno = HOST_NOT_FOUND;

	return NULL;
}

static struct protoent protos[] = {
    {"icmp", proto_aliases, 1},
    {"tcp", proto_aliases, 6},
    {"udp", proto_aliases, 17},
    {NULL, NULL, 0}};

struct protoent* getprotobyname(const char* name) {
	struct protoent* p;

	for(p = protos; p->p_name != NULL; p++) {
		if(strcmp(p->p_name, name) == 0) return p;
	}

	return NULL;
}

struct protoent* getprotobynumber(int number) {
	struct protoent* p;

	for(p = protos; p->p_name != NULL; p++) {
		if(p->p_proto == number) return p;
	}

	return NULL;
}

static struct servent servs[] = {
    {"echo", serv_aliases, 7, "tcp"},
    {"echo", serv_aliases, 7, "udp"},
    {"ftp", serv_aliases, 21, "tcp"},
    {"telnet", serv_aliases, 23, "tcp"},
    {"smtp", serv_aliases, 25, "tcp"},
    {"domain", serv_aliases, 53, "udp"},
    {"bootps", serv_aliases, 67, "udp"},
    {"bootpc", serv_aliases, 68, "udp"},
    {"tftp", serv_aliases, 69, "udp"},
    {"http", serv_aliases, 80, "tcp"},
    {"sunrpc", serv_aliases, 111, "tcp"},
    {"ntp", serv_aliases, 123, "udp"},
    {"netbios-ns", serv_aliases, 137, "udp"},
    {"netbios-dgm", serv_aliases, 138, "udp"},
    {"netbios-ssn", serv_aliases, 139, "tcp"},
    {"snmp", serv_aliases, 161, "udp"},
    {"irc", serv_aliases, 194, "tcp"},
    {"https", serv_aliases, 443, "tcp"},
    {"exec", serv_aliases, 512, "tcp"},
    {"login", serv_aliases, 513, "tcp"},
    {"shell", serv_aliases, 514, "tcp"},
    {"printer", serv_aliases, 515, "tcp"},
    {"talk", serv_aliases, 517, "udp"},
    {NULL, NULL, 0, NULL}};

struct servent* getservbyname(const char* name, const char* proto) {
	struct servent* s;

	for(s = servs; s->s_name != NULL; s++) {
		if(strcmp(s->s_name, name) != 0) continue;
		if(proto != NULL && s->s_proto != NULL && strcmp(s->s_proto, proto) != 0) continue;

		serv	= *s;
		serv.s_port = htons((u_int16_t)s->s_port);

		return &serv;
	}

	return NULL;
}

struct servent* getservbyport(int port, const char* proto) {
	struct servent* s;

	for(s = servs; s->s_name != NULL; s++) {
		if((int)htons((u_int16_t)s->s_port) != port) continue;
		if(proto != NULL && s->s_proto != NULL && strcmp(s->s_proto, proto) != 0) continue;

		serv	= *s;
		serv.s_port = htons((u_int16_t)s->s_port);

		return &serv;
	}

	return NULL;
}

void sethostent(int stayopen) {
	(void)stayopen;
}

void endhostent(void) {
}

void setnetent(int stayopen) {
	(void)stayopen;
}

void endnetent(void) {
}

void setprotoent(int stayopen) {
	(void)stayopen;
}

void endprotoent(void) {
}

void setservent(int stayopen) {
	(void)stayopen;
}

void endservent(void) {
}

void herror(const char* s) {
	if(s != NULL && *s != '\0') fprintf(stderr, "%s: ", s);

	fprintf(stderr, "%s\n", hstrerror(h_errno));
}

char* hstrerror(int err) {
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
		return "Unknown error";
	}
}
