/*
 * Copyright (c) 1984, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Sun Microsystems, Inc.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

/*
 * arp - display, set, and delete arp table entries
 */

#include <sys/socket.h>
#include <sys/ioctl.h>

#include <net/if.h>
#include <net/if_arp.h>
#include <net/ethernet.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <err.h>
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int nflag;
static int s = -1;

static void usage(void) {
	fprintf(stderr,
		"usage: arp [-n] hostname\n"
		"       arp [-n] -a\n"
		"       arp -d hostname [pub]\n"
		"       arp -s hostname ether_addr [temp] [pub] [interface]\n"
		"       arp -f filename\n");
	exit(1);
}

static void getsocket(void) {
	if(s < 0) {
		s = socket(AF_INET, SOCK_DGRAM, 0);
		if(s < 0) err(1, "socket");
	}
}

static u_int32_t getaddr(const char* host) {
	struct hostent* hp;
	u_int32_t	addr;

	if(inet_aton(host, (struct in_addr*)&addr)) return ntohl(addr);
	hp = gethostbyname(host);
	if(hp == NULL || hp->h_addr_list[0] == NULL)
		errx(1, "%s: unknown host", host);
	memcpy(&addr, hp->h_addr_list[0], sizeof(addr));
	return ntohl(addr);
}

static void fill_pa(struct arpreq* req, u_int32_t ip) {
	struct sockaddr_in* sin = (struct sockaddr_in*)&req->arp_pa;

	memset(req, 0, sizeof(*req));
	sin->sin_len	     = sizeof(*sin);
	sin->sin_family	     = AF_INET;
	sin->sin_addr.s_addr = htonl(ip);
}

static void print_entry(const struct arpreq* req) {
	const struct sockaddr_in* sin  = (const struct sockaddr_in*)&req->arp_pa;
	struct hostent*		  hp   = NULL;
	const char*		  host = "?";
	char			  ipbuf[16];

	strcpy(ipbuf, inet_ntoa(sin->sin_addr));
	if(!nflag)
		hp = gethostbyaddr((const char*)&sin->sin_addr,
				   sizeof(sin->sin_addr), AF_INET);
	if(hp != NULL) host = hp->h_name;
	printf("%s (%s) at ", host, ipbuf);
	if(req->arp_flags & ATF_COM)
		printf("%s", ether_ntoa((const struct ether_addr*)req->arp_ha.sa_data));
	else
		printf("(incomplete)");
	if(req->arp_flags & ATF_PERM) printf(" permanent");
	if(req->arp_flags & ATF_PUBL) printf(" published");
	if(req->arp_dev[0] != '\0') printf(" on %s", req->arp_dev);
	printf("\n");
}

/* Dump the entire arp table: arp_pa zero, arp_flags is the index. */
static void dump(void) {
	struct arpreq req;
	int	      i;

	getsocket();
	for(i = 0;; i++) {
		memset(&req, 0, sizeof(req));
		req.arp_flags = i;
		if(ioctl(s, SIOCGARP, &req) < 0) {
			if(errno == ENXIO) break;
			err(1, "ioctl (SIOCGARP)");
		}
		print_entry(&req);
	}
}

/* Display an individual arp entry */
static void get(const char* host) {
	struct arpreq  req;
	u_int32_t      ip = getaddr(host);
	char	       ipbuf[16];
	struct in_addr in;

	getsocket();
	fill_pa(&req, ip);
	if(ioctl(s, SIOCGARP, &req) < 0) {
		if(errno == ENXIO) {
			in.s_addr = htonl(ip);
			strcpy(ipbuf, inet_ntoa(in));
			printf("%s (%s) -- no entry\n", host, ipbuf);
			exit(1);
		}
		err(1, "ioctl (SIOCGARP)");
	}
	print_entry(&req);
}

/* First non-loopback interface, for -s without an interface name. */
static int default_dev(char* dev) {
	struct ifconf ifc;
	struct ifreq* ifr;
	char	      buf[1024];
	int	      i;

	ifc.ifc_len = sizeof(buf);
	ifc.ifc_buf = buf;
	if(ioctl(s, SIOCGIFCONF, &ifc) < 0) return -1;
	for(i = 0; i + (int)sizeof(struct ifreq) <= ifc.ifc_len;
	    i += sizeof(struct ifreq)) {
		struct ifreq freq;

		ifr = (struct ifreq*)(buf + i);
		memset(&freq, 0, sizeof(freq));
		strncpy(freq.ifr_name, ifr->ifr_name, IFNAMSIZ - 1);
		if(ioctl(s, SIOCGIFFLAGS, &freq) < 0) continue;
		if(freq.ifr_flags & IFF_LOOPBACK) continue;
		strncpy(dev, ifr->ifr_name, IFNAMSIZ - 1);
		dev[IFNAMSIZ - 1] = '\0';
		return 0;
	}
	return -1;
}

/* Set an individual arp entry */
static int set(int argc, char* argv[]) {
	struct arpreq	   req;
	struct ether_addr* ea;
	const char*	   host	 = argv[0];
	const char*	   eaddr = argv[1];
	const char*	   dev	 = NULL;
	int		   i;

	getsocket();
	fill_pa(&req, getaddr(host));
	ea = ether_aton(eaddr);
	if(ea == NULL) {
		fprintf(stderr, "arp: invalid Ethernet address '%s'\n", eaddr);
		return 1;
	}
	req.arp_ha.sa_len    = 6;
	req.arp_ha.sa_family = AF_LINK;
	memcpy(req.arp_ha.sa_data, ea, 6);
	req.arp_flags = ATF_PERM;
	for(i = 2; i < argc; i++) {
		if(strncmp(argv[i], "temp", 4) == 0)
			req.arp_flags &= ~ATF_PERM;
		else if(strncmp(argv[i], "pub", 3) == 0)
			req.arp_flags |= ATF_PUBL;
		else if(strncmp(argv[i], "trail", 5) == 0)
			printf("%s: Sending trailers is no longer supported\n", host);
		else
			dev = argv[i];
	}
	if(dev != NULL)
		strncpy(req.arp_dev, dev, IFNAMSIZ - 1);
	else if(default_dev(req.arp_dev) < 0)
		errx(1, "no interface for %s", host);
	if(ioctl(s, SIOCSARP, &req) < 0) {
		warn("ioctl (SIOCSARP)");
		return 1;
	}
	return 0;
}

/* Delete an arp entry */
static int delete_entry(const char* host) {
	struct arpreq  req;
	struct in_addr in;
	char	       ipbuf[16];
	u_int32_t      ip = getaddr(host);

	getsocket();
	fill_pa(&req, ip);
	if(ioctl(s, SIOCDARP, &req) < 0) {
		warn("%s", host);
		return 1;
	}
	in.s_addr = htonl(ip);
	strcpy(ipbuf, inet_ntoa(in));
	printf("%s (%s) deleted\n", host, ipbuf);
	return 0;
}

/* Process a file to set standard arp entries */
static int file(const char* name) {
	FILE* fp;
	int   i, retval;
	char  line[100], arg[5][50], *args[5];

	if((fp = fopen(name, "r")) == NULL) err(1, "cannot open %s", name);
	for(i = 0; i < 5; i++) args[i] = &arg[i][0];
	retval = 0;
	while(fgets(line, sizeof(line), fp) != NULL) {
		i = sscanf(line, "%s %s %s %s %s", arg[0], arg[1], arg[2],
			   arg[3], arg[4]);
		if(i < 2) {
			fprintf(stderr, "arp: bad line: %s", line);
			retval = 1;
			continue;
		}
		if(set(i, args)) retval = 1;
	}
	fclose(fp);
	return retval;
}

int main(int argc, char* argv[]) {
	int ch;
	int mode = 0;

	while((ch = getopt(argc, argv, "adnfs")) != -1) {
		switch(ch) {
		case 'a':
		case 'd':
		case 'f':
		case 's':
			if(mode != 0) usage();
			mode = ch;
			break;
		case 'n':
			nflag = 1;
			break;
		default:
			usage();
		}
	}
	argc -= optind;
	argv += optind;

	switch(mode) {
	case 'a':
		if(argc != 0) usage();
		dump();
		return 0;
	case 'd':
		if(argc < 1 || argc > 2) usage();
		if(argc == 2 && strncmp(argv[1], "pub", 3) != 0) usage();
		return delete_entry(argv[0]) ? 1 : 0;
	case 'f':
		if(argc != 1) usage();
		return file(argv[0]) ? 1 : 0;
	case 's':
		if(argc < 2 || argc > 5) usage();
		return set(argc, argv) ? 1 : 0;
	default:
		if(argc != 1) usage();
		get(argv[0]);
		return 0;
	}
}
