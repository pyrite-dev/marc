#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <stdlib.h>
#include <string.h>

static int parse_port(const char* service, int socktype, int protocol, int flags, unsigned short* port_out) {
	long v;
	const char* p;

	if(service == NULL || *service == '\0') {
		*port_out = 0;
		return 0;
	}

	if(flags & AI_NUMERICSERV) {
		v = 0;
		for(p = service; *p != '\0'; p++) {
			if(*p < '0' || *p > '9') return EAI_SERVICE;
			v = v * 10 + (*p - '0');
			if(v > 65535) return EAI_SERVICE;
		}
		*port_out = (unsigned short)v;
		return 0;
	}

	{
		int numeric = 1;
		v = 0;
		for(p = service; *p != '\0'; p++) {
			if(*p < '0' || *p > '9') {
				numeric = 0;
				break;
			}
			v = v * 10 + (*p - '0');
			if(v > 65535) return EAI_SERVICE;
		}
		if(numeric) {
			*port_out = (unsigned short)v;
			return 0;
		}
	}

	{
		const char* proto = NULL;
		struct servent* se;
		if(socktype == SOCK_STREAM || protocol == IPPROTO_TCP) proto = "tcp";
		else if(socktype == SOCK_DGRAM || protocol == IPPROTO_UDP) proto = "udp";
		se = getservbyname(service, proto);
		if(se == NULL) return EAI_SERVICE;
		*port_out = (unsigned short)ntohs((unsigned short)se->s_port);
	}
	return 0;
}

static struct addrinfo* make_ai(int family, int socktype, int protocol, const struct sockaddr* sa, socklen_t salen) {
	struct addrinfo* ai;
	void*		addr;

	ai = (struct addrinfo*)malloc(sizeof(*ai));
	if(ai == NULL) return NULL;
	addr = malloc(salen);
	if(addr == NULL) {
		free(ai);
		return NULL;
	}
	memcpy(addr, sa, salen);
	memset(ai, 0, sizeof(*ai));
	ai->ai_family	 = family;
	ai->ai_socktype	 = socktype;
	ai->ai_protocol	 = protocol;
	ai->ai_addrlen	 = salen;
	ai->ai_addr	 = (struct sockaddr*)addr;
	ai->ai_next	 = NULL;
	return ai;
}

static struct addrinfo* make_v4(const struct in_addr* in, unsigned short port, int socktype, int protocol) {
	struct sockaddr_in sin;

	memset(&sin, 0, sizeof(sin));
	sin.sin_len    = (unsigned char)sizeof(sin);
	sin.sin_family = AF_INET;
	sin.sin_port   = htons(port);
	sin.sin_addr   = *in;
	return make_ai(AF_INET, socktype, protocol, (const struct sockaddr*)&sin, (socklen_t)sizeof(sin));
}

static struct addrinfo* make_v6(const struct in6_addr* in, unsigned short port, int socktype, int protocol) {
	struct sockaddr_in6 sin6;

	memset(&sin6, 0, sizeof(sin6));
	sin6.sin6_len    = (unsigned char)sizeof(sin6);
	sin6.sin6_family = AF_INET6;
	sin6.sin6_port   = htons(port);
	sin6.sin6_addr   = *in;
	return make_ai(AF_INET6, socktype, protocol, (const struct sockaddr*)&sin6, (socklen_t)sizeof(sin6));
}

int getaddrinfo(const char* node, const char* service, const struct addrinfo* hints, struct addrinfo** res) {
	struct addrinfo defaults;
	int		family;
	int		socktype;
	int		protocol;
	int		flags;
	unsigned short	port = 0;
	int		r;
	struct addrinfo* head = NULL;
	struct addrinfo** tail = &head;
	int		resolved = 0;

	if(res == NULL) return EAI_FAIL;
	*res = NULL;

	if(hints != NULL) defaults = *hints;
	else memset(&defaults, 0, sizeof(defaults));

	family	 = defaults.ai_family;
	socktype = defaults.ai_socktype;
	protocol = defaults.ai_protocol;
	flags	 = defaults.ai_flags;

	if(flags & ~(AI_PASSIVE | AI_CANONNAME | AI_NUMERICHOST | AI_NUMERICSERV)) return EAI_BADFLAGS;

	if(family == AF_UNSPEC) family = AF_UNSPEC;
	else if(family != AF_INET && family != AF_INET6) return EAI_FAMILY;

	if(socktype == 0) socktype = SOCK_STREAM;
	else if(socktype != SOCK_STREAM && socktype != SOCK_DGRAM && socktype != SOCK_RAW) return EAI_SOCKTYPE;

	if(protocol == 0) {
		if(socktype == SOCK_STREAM) protocol = IPPROTO_TCP;
		else if(socktype == SOCK_DGRAM) protocol = IPPROTO_UDP;
	} else if(protocol != IPPROTO_TCP && protocol != IPPROTO_UDP) {
		return EAI_SOCKTYPE;
	}

	r = parse_port(service, socktype, protocol, flags, &port);
	if(r != 0) return r;

	if(node == NULL) {
		struct in6_addr in6;
		struct in_addr in4;
		memset(&in6, 0, sizeof(in6));
		memset(&in4, 0, sizeof(in4));
		if(flags & AI_PASSIVE) {
			if(family == AF_INET) {
				head = make_v4(&in4, port, socktype, protocol);
				if(head == NULL) return EAI_MEMORY;
				*res = head;
				return 0;
			}
			head = make_v6(&in6, port, socktype, protocol);
			if(head == NULL) return EAI_MEMORY;
			*res = head;
			return 0;
		}
		if(family == AF_INET) {
			in4.s_addr = htonl(INADDR_LOOPBACK);
			head = make_v4(&in4, port, socktype, protocol);
			if(head == NULL) return EAI_MEMORY;
			*res = head;
			return 0;
		}
		in6.s6_addr[15] = 1;
		head = make_v6(&in6, port, socktype, protocol);
		if(head == NULL) return EAI_MEMORY;
		*res = head;
		return 0;
	}

	if(node[0] == '\0') return EAI_NONAME;

	{
		struct in6_addr in6;
		struct in_addr in4;
		if((family == AF_UNSPEC || family == AF_INET6) && inet_pton(AF_INET6, node, &in6) == 1) {
			head = make_v6(&in6, port, socktype, protocol);
			if(head == NULL) return EAI_MEMORY;
			*res = head;
			return 0;
		}
		if((family == AF_UNSPEC || family == AF_INET) && inet_pton(AF_INET, node, &in4) == 1) {
			head = make_v4(&in4, port, socktype, protocol);
			if(head == NULL) return EAI_MEMORY;
			*res = head;
			return 0;
		}
	}

	if(flags & AI_NUMERICHOST) return EAI_NONAME;

	if(family == AF_INET6) return EAI_NONAME;

	{
		struct hostent* he = gethostbyname(node);
		int		i;
		if(he == NULL) return EAI_NONAME;
		if(he->h_addrtype != AF_INET) return EAI_FAMILY;
		for(i = 0; he->h_addr_list != NULL && he->h_addr_list[i] != NULL; i++) {
			struct in_addr in;
			struct addrinfo* ai;
			if(he->h_length != 4) break;
			memcpy(&in, he->h_addr_list[i], 4);
			ai = make_v4(&in, port, socktype, protocol);
			if(ai == NULL) {
				freeaddrinfo(head);
				return EAI_MEMORY;
			}
			*tail = ai;
			tail = &ai->ai_next;
			resolved = 1;
		}
	}
	if(!resolved) return EAI_NONAME;
	*res = head;
	return 0;
}

void freeaddrinfo(struct addrinfo* ai) {
	while(ai != NULL) {
		struct addrinfo* next = ai->ai_next;
		free(ai->ai_addr);
		free(ai->ai_canonname);
		free(ai);
		ai = next;
	}
}

const char* gai_strerror(int errcode) {
	switch(errcode) {
	case 0:
		return "Success";
	case EAI_BADFLAGS:
		return "Bad value for ai_flags";
	case EAI_NONAME:
		return "Name or service not known";
	case EAI_AGAIN:
		return "Temporary failure in name resolution";
	case EAI_FAIL:
		return "Non-recoverable failure in name resolution";
	case EAI_FAMILY:
		return "ai_family not supported";
	case EAI_SOCKTYPE:
		return "ai_socktype not supported";
	case EAI_SERVICE:
		return "Servname not supported for ai_socktype";
	case EAI_MEMORY:
		return "Memory allocation failure";
	case EAI_SYSTEM:
		return "System error";
	case EAI_OVERFLOW:
		return "Argument buffer overflow";
	default:
		return "Unknown error";
	}
}
