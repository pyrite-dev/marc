#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>

#include <net/if.h>
#include <net/if_arp.h>
#include <net/route.h>
#include <net/ethernet.h>
#include <netinet/in.h>
#include <netinet/in_pcb.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int s;	  /* AF_INET socket for ioctls */
static int nflag; /* numeric output */
static int aflag; /* show listening sockets too */
static int hdrshown;

static void usage(void) {
	fprintf(stderr,
		"usage: netstat [-an] [-p protocol]\n"
		"       netstat -i [-n]\n"
		"       netstat -r [-n]\n"
		"       netstat -a is implied by -p\n");
	exit(1);
}

/* "host.port" or "host:port" style endpoint, host byte order addr */
static void endpoint(char* buf, size_t len, u_int32_t addr, u_short port,
		     const char* proto) {
	struct in_addr in;
	char	       host[64];
	const char*    serv = NULL;

	in.s_addr = htonl(addr);
	if(addr == 0) {
		snprintf(host, sizeof(host), "*");
	} else if(!nflag) {
		struct hostent* he = gethostbyaddr((char*)&in, sizeof(in), AF_INET);

		if(he != NULL) snprintf(host, sizeof(host), "%s", he->h_name);
		else
			snprintf(host, sizeof(host), "%s", inet_ntoa(in));
	} else {
		snprintf(host, sizeof(host), "%s", inet_ntoa(in));
	}
	if(port == 0) {
		snprintf(buf, len, "%s.*", host);
		return;
	}
	if(!nflag) {
		struct servent* se = getservbyport(htons(port), proto);

		if(se != NULL) serv = se->s_name;
	}
	if(serv != NULL) snprintf(buf, len, "%s.%s", host, serv);
	else
		snprintf(buf, len, "%s.%u", host, (unsigned)port);
}

static const char* tcp_state(int state) {
	static const char* names[] = {
	    "CLOSED",
	    "LISTEN",
	    "SYN_SENT",
	    "SYN_RCVD",
	    "ESTABLISHED",
	    "CLOSE_WAIT",
	    "FIN_WAIT_1",
	    "CLOSING",
	    "LAST_ACK",
	    "FIN_WAIT_2",
	    "TIME_WAIT",
	};

	if(state < 0 || state > 10) return "?";
	return names[state];
}

static void show_proto(int proto, const char* name) {
	struct inpcbreq req;
	int		i;

	for(i = 0;; i++) {
		char local[80], foreign[80];

		memset(&req, 0, sizeof(req));
		req.inpr_proto = proto;
		req.inpr_index = i;
		if(ioctl(s, SIOCGPCB, &req) != 0) {
			if(errno == ESRCH) break;
			warn("SIOCGPCB");
			return;
		}
		if(!aflag && (req.inpr_flags & INPR_LISTENING) != 0) continue;
		if(!hdrshown) {
			printf("Active Internet connections%s\n",
			       aflag ? " (including servers)" : "");
			printf("%-5s %-6s %-6s %-22s %-22s %s\n", "Proto",
			       "Recv-Q", "Send-Q", "Local Address",
			       "Foreign Address", "State");
			hdrshown = 1;
		}
		endpoint(local, sizeof(local), req.inpr_laddr, req.inpr_lport, name);
		endpoint(foreign, sizeof(foreign), req.inpr_faddr,
			 req.inpr_fport, name);
		printf("%-5s %-6d %-6d %-22s %-22s %s\n", name, req.inpr_rcvcc,
		       req.inpr_sndcc, local, foreign,
		       proto == IPPROTO_TCP			? tcp_state(req.inpr_state)
		       : (req.inpr_flags & INPR_CONNECTED) != 0 ? "CONNECTED"
								: "");
	}
}

static void show_interfaces(void) {
	struct ifconf ifc;
	char	      buf[1024];
	int	      i, n;

	memset(&ifc, 0, sizeof(ifc));
	ifc.ifc_len = sizeof(buf);
	ifc.ifc_buf = buf;
	if(ioctl(s, SIOCGIFCONF, &ifc) != 0) err(1, "SIOCGIFCONF");
	printf("%-8s %-6s %-16s %-10s %-10s %-6s %-10s %-6s\n", "Name", "Mtu",
	       "Network", "Ipkts", "Ierrs", "Opkts", "Oerrs", "Colls");
	n = ifc.ifc_len / (int)sizeof(struct ifreq);
	for(i = 0; i < n; i++) {
		struct ifreq*	 ifr = &ifc.ifc_req[i];
		struct ifdatareq req;
		struct in_addr	 in;
		char		 net[64];

		memset(&req, 0, sizeof(req));
		snprintf(req.ifdr_name, IFNAMSIZ, "%s", ifr->ifr_name);
		if(ioctl(s, SIOCGIFDATA, &req) != 0) {
			warn("SIOCGIFDATA %s", ifr->ifr_name);
			continue;
		}
		if(ifr->ifr_addr.sa_family == AF_INET) {
			in = ((struct sockaddr_in*)&ifr->ifr_addr)->sin_addr;
			snprintf(net, sizeof(net), "%s", inet_ntoa(in));
		} else {
			snprintf(net, sizeof(net), "-");
		}
		printf("%-8s %-6d %-16s %-10lu %-10lu %-6lu %-10lu %-6lu\n",
		       ifr->ifr_name, req.ifdr_mtu, net, req.ifdr_ipackets,
		       req.ifdr_ierrors, req.ifdr_opackets, req.ifdr_oerrors,
		       req.ifdr_collisions);
	}
}

static void show_routes(void) {
	struct rtireq req;
	int	      i;

	printf("%-18s %-18s %-8s %-8s %s\n", "Destination", "Gateway", "Flags",
	       "Netif", "Expire");
	for(i = 0;; i++) {
		struct in_addr dst, gw, mask;
		char	       dbuf[64], gbuf[64], flags[16];
		int	       f = 0;

		memset(&req, 0, sizeof(req));
		req.rt_index = i;
		if(ioctl(s, SIOCGRT, &req) != 0) {
			if(errno == ESRCH) break;
			warn("SIOCGRT");
			return;
		}
		dst  = ((struct sockaddr_in*)&req.rt_dst)->sin_addr;
		gw   = ((struct sockaddr_in*)&req.rt_gateway)->sin_addr;
		mask = ((struct sockaddr_in*)&req.rt_netmask)->sin_addr;
		if(dst.s_addr == 0 && mask.s_addr == 0)
			snprintf(dbuf, sizeof(dbuf), "default");
		else if((req.rt_flags & RTF_HOST) != 0)
			snprintf(dbuf, sizeof(dbuf), "%s", inet_ntoa(dst));
		else {
			u_int32_t m    = ntohl(mask.s_addr);
			int	  plen = 0;

			while(m != 0) {
				plen += (int)(m & 1);
				m >>= 1;
			}
			snprintf(dbuf, sizeof(dbuf), "%s/%d", inet_ntoa(dst), plen);
		}
		if((req.rt_flags & RTF_GATEWAY) != 0)
			snprintf(gbuf, sizeof(gbuf), "%s", inet_ntoa(gw));
		else
			snprintf(gbuf, sizeof(gbuf), "link#%s", req.rt_dev);
		flags[f++] = 'U';
		if((req.rt_flags & RTF_GATEWAY) != 0) flags[f++] = 'G';
		if((req.rt_flags & RTF_HOST) != 0) flags[f++] = 'H';
		if((req.rt_flags & RTF_LOCAL) != 0) flags[f++] = 'L';
		flags[f] = '\0';
		printf("%-18s %-18s %-8s %-8s %s\n", dbuf, gbuf, flags,
		       req.rt_dev, "");
	}
}

static void show_arp(void) {
	struct arpreq req;
	int	      i;

	printf("ARP table:\n");
	for(i = 0;; i++) {
		struct in_addr	   in;
		struct ether_addr* ea;
		char		   flags[16];
		int		   f = 0;

		memset(&req, 0, sizeof(req));
		req.arp_pa.sa_family = AF_UNSPEC;
		req.arp_flags	     = i;
		if(ioctl(s, SIOCGARP, &req) != 0) {
			if(errno == ENXIO || errno == ESRCH) break;
			warn("SIOCGARP");
			return;
		}
		in = ((struct sockaddr_in*)&req.arp_pa)->sin_addr;
		ea = (struct ether_addr*)req.arp_ha.sa_data;
		if((req.arp_flags & ATF_COM) != 0) flags[f++] = 'C';
		if((req.arp_flags & ATF_PERM) != 0) flags[f++] = 'P';
		if((req.arp_flags & ATF_PUBL) != 0) flags[f++] = 'p';
		flags[f] = '\0';
		printf("%-18s %-18s %-8s %s\n", inet_ntoa(in), ether_ntoa(ea),
		       flags, req.arp_dev);
	}
}

int main(int argc, char** argv) {
	int	    ch;
	int	    iflag = 0, rflag = 0;
	const char* proto = NULL;

	while((ch = getopt(argc, argv, "ainp:r")) != -1) {
		switch(ch) {
		case 'a':
			aflag = 1;
			break;
		case 'i':
			iflag = 1;
			break;
		case 'n':
			nflag = 1;
			break;
		case 'p':
			proto = optarg;
			aflag = 1;
			break;
		case 'r':
			rflag = 1;
			break;
		default:
			usage();
		}
	}
	if(optind != argc) usage();

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if(s < 0) err(1, "socket");

	if(iflag) {
		show_interfaces();
		return 0;
	}
	if(rflag) {
		show_routes();
		show_arp();
		return 0;
	}
	if(proto != NULL) {
		if(strcmp(proto, "tcp") == 0)
			show_proto(IPPROTO_TCP, "tcp");
		else if(strcmp(proto, "udp") == 0)
			show_proto(IPPROTO_UDP, "udp");
		else if(strcmp(proto, "icmp") == 0)
			show_proto(IPPROTO_ICMP, "icmp");
		else
			errx(1, "%s: unknown protocol", proto);
		return 0;
	}
	show_proto(IPPROTO_TCP, "tcp");
	show_proto(IPPROTO_UDP, "udp");
	return 0;
}
