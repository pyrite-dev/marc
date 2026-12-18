#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GAI_MAX_ADDRS 8

struct gai_addr {
	int		family;
	struct in_addr	v4;
	struct in6_addr v6;
};

struct gai_service {
	int	       socktype;
	int	       protocol;
	unsigned short port;
};

static struct addrinfo* make_ai(int family, int socktype, int protocol, const struct sockaddr* sa, socklen_t salen, const char* canon) {
	struct addrinfo* ai;
	void*		 addr;

	ai = malloc(sizeof(*ai));
	if(ai == NULL) return NULL;
	addr = malloc(salen);
	if(addr == NULL) {
		free(ai);
		return NULL;
	}
	memcpy(addr, sa, salen);
	memset(ai, 0, sizeof(*ai));
	ai->ai_family	= family;
	ai->ai_socktype = socktype;
	ai->ai_protocol = protocol;
	ai->ai_addrlen	= salen;
	ai->ai_addr	= (struct sockaddr*)addr;
	if(canon != NULL) {
		ai->ai_canonname = malloc(strlen(canon) + 1);
		if(ai->ai_canonname == NULL) {
			free(addr);
			free(ai);
			return NULL;
		}
		strcpy(ai->ai_canonname, canon);
	}
	return ai;
}

static struct addrinfo* make_addr(const struct gai_addr* a, unsigned short port, int socktype, int protocol, const char* canon) {
	if(a->family == AF_INET6) {
		struct sockaddr_in6 sin6;

		memset(&sin6, 0, sizeof(sin6));
		sin6.sin6_len	 = (unsigned char)sizeof(sin6);
		sin6.sin6_family = AF_INET6;
		sin6.sin6_port	 = htons(port);
		sin6.sin6_addr	 = a->v6;
		return make_ai(AF_INET6, socktype, protocol, (const struct sockaddr*)&sin6, (socklen_t)sizeof(sin6), canon);
	}
	{
		struct sockaddr_in sin;

		memset(&sin, 0, sizeof(sin));
		sin.sin_len    = (unsigned char)sizeof(sin);
		sin.sin_family = AF_INET;
		sin.sin_port   = htons(port);
		sin.sin_addr   = a->v4;
		return make_ai(AF_INET, socktype, protocol, (const struct sockaddr*)&sin, (socklen_t)sizeof(sin), canon);
	}
}

void freeaddrinfo(struct addrinfo* ai) {
	while(ai != NULL) {
		struct addrinfo* next = ai->ai_next;

		free(ai->ai_canonname);
		free(ai->ai_addr);
		free(ai);
		ai = next;
	}
}

static int parse_numeric_service(const char* serv, unsigned short* port) {
	const char* p;
	long	    v = 0;

	if(serv == NULL || serv[0] == '\0') return 0;
	for(p = serv; *p != '\0'; p++) {
		if(*p < '0' || *p > '9') return 0;
		v = v * 10 + (*p - '0');
		if(v > 65535) return 0;
	}
	*port = (unsigned short)v;
	return 1;
}

static int default_services(int socktype, int protocol, unsigned short port, struct gai_service* svc) {
	if(socktype != 0) {
		svc[0].socktype = socktype;
		svc[0].protocol = protocol;
		if(svc[0].protocol == 0 && socktype == SOCK_STREAM) svc[0].protocol = IPPROTO_TCP;
		if(svc[0].protocol == 0 && socktype == SOCK_DGRAM) svc[0].protocol = IPPROTO_UDP;
		svc[0].port = port;
		return 1;
	}
	if(protocol == IPPROTO_TCP) {
		svc[0].socktype = SOCK_STREAM;
		svc[0].protocol = IPPROTO_TCP;
		svc[0].port	= port;
		return 1;
	}
	if(protocol == IPPROTO_UDP) {
		svc[0].socktype = SOCK_DGRAM;
		svc[0].protocol = IPPROTO_UDP;
		svc[0].port	= port;
		return 1;
	}
	svc[0].socktype = SOCK_STREAM;
	svc[0].protocol = IPPROTO_TCP;
	svc[0].port	= port;
	svc[1].socktype = SOCK_DGRAM;
	svc[1].protocol = IPPROTO_UDP;
	svc[1].port	= port;
	return 2;
}

int getaddrinfo(const char* node, const char* serv, const struct addrinfo* hints, struct addrinfo** res) {
	int		   family   = AF_UNSPEC;
	int		   socktype = 0;
	int		   protocol = 0;
	int		   flags    = 0;
	struct gai_addr	   addrs[GAI_MAX_ADDRS];
	int		   naddr = 0;
	struct gai_service services[2];
	int		   nserv = 0;
	const char*	   canon = NULL;
	struct addrinfo*   head	 = NULL;
	struct addrinfo**  tail	 = &head;
	int		   i, j;

	if(res == NULL) return EAI_BADFLAGS;
	*res = NULL;
	if(node == NULL && serv == NULL) return EAI_NONAME;
	if(hints != NULL) {
		family	 = hints->ai_family;
		socktype = hints->ai_socktype;
		protocol = hints->ai_protocol;
		flags	 = hints->ai_flags;
	}
	if(flags & ~(AI_PASSIVE | AI_CANONNAME | AI_NUMERICHOST | AI_NUMERICSERV)) return EAI_BADFLAGS;
	if(family != AF_UNSPEC && family != AF_INET && family != AF_INET6) return EAI_FAMILY;
	if(socktype != 0 && socktype != SOCK_STREAM && socktype != SOCK_DGRAM && socktype != SOCK_RAW) return EAI_SOCKTYPE;
	if(socktype == SOCK_STREAM && protocol != 0 && protocol != IPPROTO_TCP) return EAI_SOCKTYPE;
	if(socktype == SOCK_DGRAM && protocol != 0 && protocol != IPPROTO_UDP) return EAI_SOCKTYPE;
	if(socktype == 0 && protocol != 0 && protocol != IPPROTO_TCP && protocol != IPPROTO_UDP) return EAI_SOCKTYPE;

	memset(addrs, 0, sizeof(addrs));
	memset(services, 0, sizeof(services));

	if(serv != NULL && serv[0] != '\0') {
		unsigned short numport;

		if(parse_numeric_service(serv, &numport)) {
			nserv = default_services(socktype, protocol, numport, services);
		} else {
			struct servent* se;

			if(flags & AI_NUMERICSERV) return EAI_NONAME;
			if(socktype == SOCK_RAW) return EAI_SERVICE;
			if(socktype == 0 || socktype == SOCK_STREAM) {
				if(protocol == 0 || protocol == IPPROTO_TCP) {
					se = getservbyname(serv, "tcp");
					if(se != NULL) {
						services[nserv].socktype = SOCK_STREAM;
						services[nserv].protocol = IPPROTO_TCP;
						services[nserv].port	 = ntohs((unsigned short)se->s_port);
						nserv++;
					}
				}
			}
			if(socktype == 0 || socktype == SOCK_DGRAM) {
				if(protocol == 0 || protocol == IPPROTO_UDP) {
					se = getservbyname(serv, "udp");
					if(se != NULL) {
						services[nserv].socktype = SOCK_DGRAM;
						services[nserv].protocol = IPPROTO_UDP;
						services[nserv].port	 = ntohs((unsigned short)se->s_port);
						nserv++;
					}
				}
			}
			if(nserv == 0) return EAI_SERVICE;
		}
	} else {
		nserv = default_services(socktype, protocol, 0, services);
	}

	if(node == NULL) {
		if(family == AF_UNSPEC || family == AF_INET) {
			addrs[naddr].family    = AF_INET;
			addrs[naddr].v4.s_addr = htonl((flags & AI_PASSIVE) ? INADDR_ANY : INADDR_LOOPBACK);
			naddr++;
		}
		if(family == AF_UNSPEC || family == AF_INET6) {
			addrs[naddr].family = AF_INET6;
			if(!(flags & AI_PASSIVE)) addrs[naddr].v6.s6_addr[15] = 1;
			naddr++;
		}
	} else if(node[0] == '\0') {
		return EAI_NONAME;
	} else {
		struct in6_addr in6;
		struct in_addr	in4;
		int		numeric = 0;

		if((family == AF_UNSPEC || family == AF_INET6) && inet_pton(AF_INET6, node, &in6) == 1) {
			addrs[naddr].family = AF_INET6;
			addrs[naddr].v6	    = in6;
			naddr++;
			canon	= node;
			numeric = 1;
		} else if((family == AF_UNSPEC || family == AF_INET) && inet_pton(AF_INET, node, &in4) == 1) {
			addrs[naddr].family = AF_INET;
			addrs[naddr].v4	    = in4;
			naddr++;
			canon	= node;
			numeric = 1;
		}
		if(!numeric) {
			struct hostent* hp;

			if(flags & AI_NUMERICHOST) return EAI_NONAME;
			if(family == AF_INET6) return EAI_NONAME;
			hp = gethostbyname(node);
			if(hp == NULL) {
				if(h_errno == TRY_AGAIN) return EAI_AGAIN;
				if(h_errno == HOST_NOT_FOUND || h_errno == NO_DATA) return EAI_NONAME;
				return EAI_FAIL;
			}
			if(hp->h_addrtype != AF_INET) return EAI_FAMILY;
			if(hp->h_length != 4) return EAI_NONAME;
			canon = hp->h_name;
			for(i = 0; hp->h_addr_list != NULL && hp->h_addr_list[i] != NULL && naddr < GAI_MAX_ADDRS; i++) {
				addrs[naddr].family = AF_INET;
				memcpy(&addrs[naddr].v4, hp->h_addr_list[i], sizeof(struct in_addr));
				naddr++;
			}
			if(naddr == 0) return EAI_NONAME;
		}
	}

	for(i = 0; i < naddr; i++) {
		for(j = 0; j < nserv; j++) {
			struct addrinfo* ai;

			ai = make_addr(&addrs[i], services[j].port, services[j].socktype, services[j].protocol,
				       (flags & AI_CANONNAME) && head == NULL ? canon : NULL);
			if(ai == NULL) {
				freeaddrinfo(head);
				return EAI_MEMORY;
			}
			*tail = ai;
			tail  = &ai->ai_next;
		}
	}
	*res = head;
	return 0;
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

static int copy_out(char* dst, socklen_t dstlen, const char* src) {
	if(dst == NULL || dstlen == 0) return 0;
	if(strlen(src) + 1 > dstlen) return EAI_OVERFLOW;
	strcpy(dst, src);
	return 0;
}

int getnameinfo(const struct sockaddr* sa, socklen_t salen, char* host,
		socklen_t hostlen, char* serv, socklen_t servlen, int flags) {
	const void*    addr;
	unsigned short port;
	char	       numeric[INET6_ADDRSTRLEN];
	const char*    name;
	int	       family;
	int	       err;

	if(sa == NULL) return EAI_FAMILY;
	family = sa->sa_family;
	if(family == AF_INET) {
		const struct sockaddr_in* sin;

		if(salen < sizeof(struct sockaddr_in)) return EAI_FAMILY;
		sin  = (const struct sockaddr_in*)sa;
		addr = &sin->sin_addr;
		port = sin->sin_port;
	} else if(family == AF_INET6) {
		const struct sockaddr_in6* sin6;

		if(salen < sizeof(struct sockaddr_in6)) return EAI_FAMILY;
		sin6 = (const struct sockaddr_in6*)sa;
		addr = &sin6->sin6_addr;
		port = sin6->sin6_port;
	} else {
		return EAI_FAMILY;
	}

	if(host != NULL && hostlen > 0) {
		if(inet_ntop(family, addr, numeric, sizeof(numeric)) == NULL) return EAI_FAIL;
		name = numeric;
		if(!(flags & NI_NUMERICHOST)) {
			struct hostent* hp = NULL;

			if(family == AF_INET) {
				hp = gethostbyaddr(addr, sizeof(struct in_addr), AF_INET);
			}
			if(hp != NULL && strcmp(hp->h_name, numeric) != 0) {
				name = hp->h_name;
			} else if(flags & NI_NAMEREQD) {
				return EAI_NONAME;
			}
		}
		err = copy_out(host, hostlen, name);
		if(err != 0) return err;
	}
	if(serv != NULL && servlen > 0) {
		char buf[16];

		if(!(flags & NI_NUMERICSERV)) {
			struct servent* se;

			se = getservbyport(port, (flags & NI_DGRAM) ? "udp" : "tcp");
			if(se != NULL) return copy_out(serv, servlen, se->s_name);
		}
		sprintf(buf, "%u", ntohs(port));
		err = copy_out(serv, servlen, buf);
		if(err != 0) return err;
	}
	return 0;
}
