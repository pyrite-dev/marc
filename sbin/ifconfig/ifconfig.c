/*
 * Copyright (c) 1983, 1993
 *	The Regents of the University of California.  All rights reserved.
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

#include <sys/socket.h>
#include <sys/ioctl.h>

#include <net/if.h>
#include <net/ethernet.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int  s;
static char name[IFNAMSIZ];

static void status(const char* ifname);
static void printb(const char* str, unsigned int v, const char* bits);
static void setifflags(int value);
static void setifaddr(const char* addr);
static void setifnetmask(const char* addr);
static void getaddr(const char* str, struct sockaddr_in* sin);

#define IFFBITS \
	"\020\1UP\2BROADCAST\3DEBUG\4LOOPBACK\5POINTOPOINT\6NOTRAILERS\7RUNNING\10NOARP\
\11PROMISC\12ALLMULTI\13OACTIVE\14SIMPLEX\15LINK0\16LINK1\17LINK2\20MULTICAST"

int main(int argc, char* argv[]) {
	struct ifconf ifc;
	struct ifreq* ifr;
	char	      buf[1024];
	int	      i;

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if(s < 0) err(1, "socket");

	if(argc < 2) {
		ifc.ifc_len = sizeof(buf);
		ifc.ifc_buf = buf;
		if(ioctl(s, SIOCGIFCONF, &ifc) < 0) err(1, "ioctl (SIOCGIFCONF)");
		for(i = 0; i + (int)sizeof(struct ifreq) <= ifc.ifc_len;
		    i += sizeof(struct ifreq)) {
			ifr = (struct ifreq*)(buf + i);
			status(ifr->ifr_name);
		}
		return 0;
	}

	argc--;
	argv++;
	strncpy(name, *argv, sizeof(name) - 1);
	argc--;
	argv++;

	if(argc > 0 && strcmp(*argv, "inet") == 0) {
		argc--;
		argv++;
	}

	if(argc == 0) {
		status(name);
		return 0;
	}

	while(argc > 0) {
		if(strcmp(*argv, "up") == 0) {
			setifflags(IFF_UP);
		} else if(strcmp(*argv, "down") == 0) {
			setifflags(-IFF_UP);
		} else if(strcmp(*argv, "netmask") == 0) {
			if(argv[1] == NULL) errx(1, "'netmask' requires argument");
			setifnetmask(argv[1]);
			argc--;
			argv++;
		} else if((*argv)[0] == '-') {
			errx(1, "%s: unknown command", *argv);
		} else {
			setifaddr(*argv);
		}
		argc--;
		argv++;
	}
	return 0;
}

static void
status(const char* ifname) {
	struct ifreq	    ifr;
	struct sockaddr_in* sin;
	unsigned int	    netmask;
	int		    flags;

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name) - 1);
	if(ioctl(s, SIOCGIFFLAGS, &ifr) < 0) {
		if(errno == ENXIO) errx(1, "%s: no such interface", ifname);
		err(1, "ioctl (SIOCGIFFLAGS)");
	}
	flags = ifr.ifr_flags;

	printf("%s: ", ifname);
	printb("flags", flags, IFFBITS);
	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name) - 1);
	if(ioctl(s, SIOCGIFMTU, &ifr) == 0) printf(" mtu %d", ifr.ifr_mtu);
	putchar('\n');

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name) - 1);
	if(ioctl(s, SIOCGIFADDR, &ifr) == 0) {
		sin = (struct sockaddr_in*)&ifr.ifr_addr;
		printf("\tinet %s ", inet_ntoa(sin->sin_addr));

		memset(&ifr, 0, sizeof(ifr));
		strncpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name) - 1);
		netmask = 0;
		if(ioctl(s, SIOCGIFNETMASK, &ifr) == 0) {
			sin	= (struct sockaddr_in*)&ifr.ifr_netmask;
			netmask = ntohl(sin->sin_addr.s_addr);
		}
		printf("netmask 0x%x", netmask);

		if(flags & IFF_BROADCAST) {
			memset(&ifr, 0, sizeof(ifr));
			strncpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name) - 1);
			if(ioctl(s, SIOCGIFBRDADDR, &ifr) == 0) {
				sin = (struct sockaddr_in*)&ifr.ifr_broadaddr;
				if(sin->sin_addr.s_addr != 0)
					printf(" broadcast %s", inet_ntoa(sin->sin_addr));
			}
		}
		putchar('\n');
	} else if(errno != EADDRNOTAVAIL) {
		err(1, "ioctl (SIOCGIFADDR)");
	}

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, ifname, sizeof(ifr.ifr_name) - 1);
	if(ioctl(s, SIOCGIFHWADDR, &ifr) == 0 &&
	   ifr.ifr_hwaddr.sa_family == AF_LINK &&
	   (flags & IFF_LOOPBACK) == 0) {
		printf("\tether %s\n",
		       ether_ntoa((struct ether_addr*)ifr.ifr_hwaddr.sa_data));
	}
}

/* Print a value a la the %b format of the kernel's printf */
static void
printb(const char* str, unsigned int v, const char* bits) {
	int  i, any = 0;
	char c;

	if(bits && *bits == 8)
		printf("%s=%o", str, v);
	else
		printf("%s=%x", str, v);
	bits++;
	if(bits) {
		putchar('<');
		while((i = *bits++) != 0) {
			if(v & (1 << (i - 1))) {
				if(any) putchar(',');
				any = 1;
				for(; (c = *bits) > 32; bits++) putchar(c);
			} else {
				for(; *bits > 32; bits++);
			}
		}
		putchar('>');
	}
}

static void
setifflags(int value) {
	struct ifreq ifr;
	int	     flags;

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, name, sizeof(ifr.ifr_name) - 1);
	if(ioctl(s, SIOCGIFFLAGS, &ifr) < 0) {
		if(errno == ENXIO) errx(1, "%s: no such interface", name);
		err(1, "ioctl (SIOCGIFFLAGS)");
	}
	flags = ifr.ifr_flags;
	if(value < 0)
		flags &= ~(-value);
	else
		flags |= value;
	ifr.ifr_flags = flags;
	if(ioctl(s, SIOCSIFFLAGS, &ifr) < 0) err(1, "ioctl (SIOCSIFFLAGS)");
}

static void
setifaddr(const char* addr) {
	struct ifreq ifr;

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, name, sizeof(ifr.ifr_name) - 1);
	getaddr(addr, (struct sockaddr_in*)&ifr.ifr_addr);
	if(ioctl(s, SIOCSIFADDR, &ifr) < 0) err(1, "ioctl (SIOCSIFADDR)");
}

static void
setifnetmask(const char* addr) {
	struct ifreq ifr;

	memset(&ifr, 0, sizeof(ifr));
	strncpy(ifr.ifr_name, name, sizeof(ifr.ifr_name) - 1);
	getaddr(addr, (struct sockaddr_in*)&ifr.ifr_netmask);
	if(ioctl(s, SIOCSIFNETMASK, &ifr) < 0) err(1, "ioctl (SIOCSIFNETMASK)");
}

static void
getaddr(const char* str, struct sockaddr_in* sin) {
	struct hostent* hp;
	u_int32_t	val;

	memset(sin, 0, sizeof(*sin));
	sin->sin_len	= sizeof(*sin);
	sin->sin_family = AF_INET;

	val = inet_addr(str);
	if(val != (u_int32_t)-1) {
		sin->sin_addr.s_addr = val;
	} else if((hp = gethostbyname(str)) != NULL) {
		memcpy(&sin->sin_addr, hp->h_addr, hp->h_length);
	} else {
		errx(1, "%s: bad value", str);
	}
}
