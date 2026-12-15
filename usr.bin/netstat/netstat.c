#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/sockio.h>

#include <net/if.h>
#include <net/route.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int s;
static int nflag;

static int get_ifaces(struct ifreq* ifr, int max) {
	struct ifconf ifc;

	memset(ifr, 0, sizeof(*ifr) * max);
	ifc.ifc_len = sizeof(*ifr) * max;
	ifc.ifc_req = ifr;

	if(ioctl(s, SIOCGIFCONF, &ifc) < 0) err(1, "SIOCGIFCONF");

	return ifc.ifc_len / (int)sizeof(struct ifreq);
}

static void print_ifaces(void) {
	struct ifreq ifr[16];
	int	     count;
	int	     i;

	count = get_ifaces(ifr, 16);

	printf("Name  Mtu   Network       Address            Ipkts Ierrs Opkts Oerrs Coll\n");

	for(i = 0; i < count; i++) {
		struct ifreq addr;
		struct ifreq mask;
		struct ifreq flags;
		struct sockaddr_in* sin;
		struct sockaddr_in* sinmask;
		char netbuf[32];

		memset(&addr, 0, sizeof(addr));
		strncpy(addr.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFADDR, &addr) < 0) continue;

		sin = (struct sockaddr_in*)&addr.ifr_addr;

		memset(&mask, 0, sizeof(mask));
		strncpy(mask.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFNETMASK, &mask) < 0) {
			sinmask = NULL;
		} else {
			sinmask = (struct sockaddr_in*)&mask.ifr_addr;
		}

		memset(&flags, 0, sizeof(flags));
		strncpy(flags.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFFLAGS, &flags) < 0) continue;

		if((flags.ifr_flags & IFF_LOOPBACK) != 0) {
			strncpy(netbuf, "127", sizeof(netbuf));
		} else if(sinmask != NULL) {
			u_int32_t net = sin->sin_addr.s_addr & sinmask->sin_addr.s_addr;

			strncpy(netbuf, inet_ntoa(*(struct in_addr*)&net), sizeof(netbuf));
		} else {
			strncpy(netbuf, "0", sizeof(netbuf));
		}

		printf("%-5s %-5d %-13s %-18s %5d %5d %5d %5d %4d\n", ifr[i].ifr_name, 1500, netbuf,
		       inet_ntoa(sin->sin_addr), 0, 0, 0, 0, 0);
	}
}

static void print_routes(void) {
	struct ifreq ifr[16];
	int	     count;
	int	     i;

	count = get_ifaces(ifr, 16);

	printf("Routing tables\n\nInternet:\n");
	printf("Destination        Gateway            Flags     Netif\n");

	for(i = 0; i < count; i++) {
		struct ifreq addr;
		struct ifreq mask;
		struct ifreq flags;
		struct ifreq gw;
		struct sockaddr_in* sin;
		struct sockaddr_in* sinmask;
		struct sockaddr_in* singw;
		u_int32_t ip;
		u_int32_t nm;
		u_int32_t gwaddr;
		char netbuf[32];
		char gwbuf[32];

		memset(&addr, 0, sizeof(addr));
		strncpy(addr.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFADDR, &addr) < 0) continue;
		sin = (struct sockaddr_in*)&addr.ifr_addr;
		ip  = sin->sin_addr.s_addr;

		memset(&mask, 0, sizeof(mask));
		strncpy(mask.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFNETMASK, &mask) < 0) {
			nm = 0xffffffffUL;
		} else {
			sinmask = (struct sockaddr_in*)&mask.ifr_addr;
			nm = sinmask->sin_addr.s_addr;
		}

		memset(&flags, 0, sizeof(flags));
		strncpy(flags.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFFLAGS, &flags) < 0) continue;

		memset(&gw, 0, sizeof(gw));
		strncpy(gw.ifr_name, ifr[i].ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFGW, &gw) < 0) {
			gwaddr = 0;
		} else {
			singw = (struct sockaddr_in*)&gw.ifr_addr;
			gwaddr = singw->sin_addr.s_addr;
		}

		if((flags.ifr_flags & IFF_LOOPBACK) == 0 && gwaddr != 0) {
			strncpy(netbuf, "default", sizeof(netbuf));
			strncpy(gwbuf, inet_ntoa(*(struct in_addr*)&gwaddr), sizeof(gwbuf));
			printf("%-18s %-18s UG        %s\n", netbuf, gwbuf, ifr[i].ifr_name);
		}

		if(ip != 0) {
			u_int32_t net = ip & nm;

			strncpy(netbuf, inet_ntoa(*(struct in_addr*)&net), sizeof(netbuf));
			strncpy(gwbuf, inet_ntoa(*(struct in_addr*)&ip), sizeof(gwbuf));

			if((flags.ifr_flags & IFF_LOOPBACK) != 0)
				printf("%-18s %-18s UH        %s\n", gwbuf, gwbuf, ifr[i].ifr_name);
			else
				printf("%-18s %-18s U         %s\n", netbuf, gwbuf, ifr[i].ifr_name);
		}
	}
}

int main(int argc, char** argv) {
	int ch;
	int do_if = 0;
	int do_route = 0;

	while((ch = getopt(argc, argv, "inrs")) != -1) {
		switch(ch) {
		case 'i':
			do_if = 1;
			break;
		case 'r':
			do_route = 1;
			break;
		case 'n':
			nflag = 1;
			break;
		case 's':
			do_if = 1;
			break;
		default:
			fprintf(stderr, "usage: netstat [-inr]\n");
			return 1;
		}
	}

	if(!do_if && !do_route) do_if = do_route = 1;

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if(s < 0) err(1, "socket");

	if(do_if) print_ifaces();
	if(do_if && do_route) printf("\n");
	if(do_route) print_routes();

	close(s);

	return 0;
}
