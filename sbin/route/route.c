#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/sockio.h>

#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int s;
static int nflag;
static int qflag;

static void fill_sin(struct sockaddr* sa, u_int32_t addr) {
	struct sockaddr_in* sin = (struct sockaddr_in*)sa;

	memset(sin, 0, sizeof(*sin));
	sin->sin_len	 = sizeof(*sin);
	sin->sin_family	 = AF_INET;
	sin->sin_addr.s_addr = addr;
}

static u_int32_t parse_addr(const char* name, int* ishost) {
	struct in_addr addr;
	struct hostent* hp;

	if(name == NULL || strcmp(name, "default") == 0) {
		if(ishost != NULL) *ishost = 0;
		return 0;
	}

	if(inet_aton(name, &addr)) {
		if(ishost != NULL) *ishost = 1;
		return addr.s_addr;
	}

	hp = gethostbyname(name);
	if(hp != NULL) {
		if(ishost != NULL) *ishost = 1;
		memcpy(&addr, hp->h_addr, 4);
		return addr.s_addr;
	}

	errx(1, "%s: bad address", name);
	return 0;
}

static void show_routes(void) {
	struct ifreq	ifr[16];
	struct ifconf	ifc;
	int		count;
	int		i;

	memset(ifr, 0, sizeof(ifr));
	ifc.ifc_len = sizeof(ifr);
	ifc.ifc_req = ifr;

	if(ioctl(s, SIOCGIFCONF, &ifc) < 0) err(1, "SIOCGIFCONF");

	count = ifc.ifc_len / (int)sizeof(struct ifreq);

	printf("Routing tables\n\nInternet:\n");
	printf("Destination        Gateway            Flags     Netif\n");

	for(i = 0; i < count; i++) {
		struct ifreq req;
		struct sockaddr_in *sin;
		struct sockaddr_in *mask;
		struct sockaddr_in *gw;
		struct ifreq flags;
		struct ifreq mreq;
		struct ifreq greq;
		u_int32_t ip;
		u_int32_t nm;
		u_int32_t gwaddr;
		char netbuf[32];
		char gwbuf[32];

		memset(&req, 0, sizeof(req));
		strncpy(req.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFADDR, &req) < 0) continue;

		sin  = (struct sockaddr_in*)&req.ifr_addr;
		ip   = sin->sin_addr.s_addr;

		memset(&flags, 0, sizeof(flags));
		strncpy(flags.ifr_name, req.ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFFLAGS, &flags) < 0) continue;

		memset(&mreq, 0, sizeof(mreq));
		strncpy(mreq.ifr_name, req.ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFNETMASK, &mreq) < 0) {
			nm = 0xffffffffUL;
		} else {
			mask = (struct sockaddr_in*)&mreq.ifr_addr;
			nm   = mask->sin_addr.s_addr;
		}

		memset(&greq, 0, sizeof(greq));
		strncpy(greq.ifr_name, req.ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFGW, &greq) < 0) {
			gwaddr = 0;
		} else {
			gw = (struct sockaddr_in*)&greq.ifr_addr;
			gwaddr = gw->sin_addr.s_addr;
		}

		if((flags.ifr_flags & IFF_LOOPBACK) == 0 && gwaddr != 0 && (flags.ifr_flags & IFF_UP) != 0) {
			strncpy(netbuf, "default", sizeof(netbuf));
			strncpy(gwbuf, inet_ntoa(*(struct in_addr*)&gwaddr), sizeof(gwbuf));
			printf("%-18s %-18s UG        %s\n", netbuf, gwbuf, req.ifr_name);
		}

		if(ip != 0) {
			u_int32_t network = ip & nm;

			strncpy(netbuf, inet_ntoa(*(struct in_addr*)&network), sizeof(netbuf));
			strncpy(gwbuf, inet_ntoa(*(struct in_addr*)&ip), sizeof(gwbuf));

			if((flags.ifr_flags & IFF_LOOPBACK) != 0)
				printf("%-18s %-18s UH        %s\n", gwbuf, gwbuf, req.ifr_name);
			else
				printf("%-18s %-18s U         %s\n", netbuf, gwbuf, req.ifr_name);
		}
	}
}

static void add_route(const char* cmd, const char* dest, const char* gateway) {
	struct ortentry rt;
	int		 ishost = 0;
	u_int32_t	 dst;
	u_int32_t	 gw;
	unsigned long	 request;

	dst = parse_addr(dest, &ishost);
	gw  = parse_addr(gateway, NULL);

	memset(&rt, 0, sizeof(rt));
	fill_sin(&rt.rt_dst, dst);
	fill_sin(&rt.rt_gateway, gw);
	rt.rt_flags = RTF_UP | RTF_GATEWAY;
	if(ishost) rt.rt_flags |= RTF_HOST;

	if(strcmp(cmd, "add") == 0 || strcmp(cmd, "change") == 0)
		request = SIOCADDRT;
	else
		request = SIOCDELRT;

	if(ioctl(s, request, &rt) < 0) err(1, "%s", cmd);

	if(!qflag) {
		if(dst == 0)
			printf("%s net default", cmd);
		else
			printf("%s %s %s", cmd, ishost ? "host" : "net", dest);

		if(gateway != NULL && *gateway != '\0') printf(": gateway %s", gateway);
		printf("\n");
	}
}

static void flush_routes(void) {
	struct ifreq	ifr[16];
	struct ifconf	ifc;
	int		count;
	int		i;
	int		deleted = 0;

	memset(ifr, 0, sizeof(ifr));
	ifc.ifc_len = sizeof(ifr);
	ifc.ifc_req = ifr;

	if(ioctl(s, SIOCGIFCONF, &ifc) < 0) err(1, "SIOCGIFCONF");
	count = ifc.ifc_len / (int)sizeof(struct ifreq);

	for(i = 0; i < count; i++) {
		struct ortentry rt;
		struct ifreq	greq;

		memset(&greq, 0, sizeof(greq));
		strncpy(greq.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFGW, &greq) < 0) continue;

		if(((struct sockaddr_in*)&greq.ifr_addr)->sin_addr.s_addr == 0) continue;

		memset(&rt, 0, sizeof(rt));
		fill_sin(&rt.rt_dst, 0);
		fill_sin(&rt.rt_gateway, 0);
		rt.rt_flags = RTF_UP | RTF_GATEWAY;

		if(ioctl(s, SIOCDELRT, &rt) == 0) deleted++;
	}

	printf("route: flushed %d route%s\n", deleted, deleted == 1 ? "" : "s");
}

static void get_route(const char* dest) {
	(void)dest;

	show_routes();
}

int main(int argc, char** argv) {
	int ch;

	while((ch = getopt(argc, argv, "nqv")) != -1) {
		switch(ch) {
		case 'n':
			nflag = 1;
			break;
		case 'q':
			qflag = 1;
			break;
		case 'v':
			break;
		default:
			fprintf(stderr, "usage: route [-nqv] add|delete|change dest gateway\n"
					"       route [-nqv] flush|show|get [dest]\n");
			return 1;
		}
	}

	argc -= optind;
	argv += optind;

	if(argc < 1) {
		show_routes();
		return 0;
	}

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if(s < 0) err(1, "socket");

	if(strcmp(argv[0], "add") == 0 || strcmp(argv[0], "delete") == 0 || strcmp(argv[0], "change") == 0) {
		if(argc < 2) errx(1, "%s: destination required", argv[0]);
		add_route(argv[0], argv[1], argc > 2 ? argv[2] : NULL);
	} else if(strcmp(argv[0], "flush") == 0) {
		flush_routes();
	} else if(strcmp(argv[0], "show") == 0) {
		show_routes();
	} else if(strcmp(argv[0], "get") == 0) {
		get_route(argc > 1 ? argv[1] : "default");
	} else {
		errx(1, "unknown command: %s", argv[0]);
	}

	close(s);

	return 0;
}
