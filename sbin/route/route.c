/*
 *
 * Copyright (c) 1983, 1989, 1991, 1993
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

static void usage(void) {
	fprintf(stderr,
		"usage: route [-n] show\n"
		"       route [-n] get dst\n"
		"       route add [-host|-net] dst [gateway] [-netmask mask] [-interface if]\n"
		"       route delete [-host|-net] dst [gateway] [-netmask mask] [-interface if]\n"
		"       route add default gateway\n");
	exit(1);
}

static u_int32_t getaddr(const char* str) {
	struct hostent* hp;
	u_int32_t	addr;

	if(inet_aton(str, (struct in_addr*)&addr)) return ntohl(addr);
	hp = gethostbyname(str);
	if(hp == NULL || hp->h_addr_list[0] == NULL) errx(1, "%s: unknown host", str);
	memcpy(&addr, hp->h_addr_list[0], sizeof(addr));
	return ntohl(addr);
}

static void fill_sin(struct sockaddr* addr, u_int32_t ip) {
	struct sockaddr_in* sin = (struct sockaddr_in*)addr;

	memset(sin, 0, sizeof(*sin));
	sin->sin_len	     = sizeof(*sin);
	sin->sin_family	     = AF_INET;
	sin->sin_addr.s_addr = htonl(ip);
}

static u_int32_t sin_addr(const struct sockaddr* addr) {
	return ntohl(((const struct sockaddr_in*)addr)->sin_addr.s_addr);
}

static char* addr_str(char* buf, u_int32_t ip) {
	struct in_addr in;

	in.s_addr = htonl(ip);
	strcpy(buf, inet_ntoa(in));
	return buf;
}

/* classful mask, as Lite2 */
static u_int32_t classmask(u_int32_t addr) {
	if((addr & 0x80000000) == 0) return 0xff000000;
	if((addr & 0xc0000000) == 0x80000000) return 0xffff0000;
	return 0xffffff00;
}

static void print_route(struct rtireq* req) {
	char flags[8], dst[16], gw[16], mask[16];
	int  i = 0;

	if(req->rt_flags & RTF_UP) flags[i++] = 'U';
	if(req->rt_flags & RTF_GATEWAY) flags[i++] = 'G';
	if(req->rt_flags & RTF_HOST) flags[i++] = 'H';
	if(req->rt_flags & RTF_LOCAL) flags[i++] = 'L';
	flags[i] = '\0';
	printf("%-18s %-18s %-18s %-6s %s\n",
	       sin_addr(&req->rt_dst) == 0 && sin_addr(&req->rt_netmask) == 0
		   ? "default"
		   : addr_str(dst, sin_addr(&req->rt_dst)),
	       sin_addr(&req->rt_gateway) != 0 ? addr_str(gw, sin_addr(&req->rt_gateway)) : "*",
	       addr_str(mask, sin_addr(&req->rt_netmask)), flags, req->rt_dev);
}

static int show(void) {
	struct rtireq req;
	int	      i;

	printf("%-18s %-18s %-18s %-6s %s\n", "Destination", "Gateway", "Netmask", "Flags",
	       "Netif");
	for(i = 0;; i++) {
		memset(&req, 0, sizeof(req));
		req.rt_index = i;
		if(ioctl(s, SIOCGRT, &req) < 0) {
			if(errno == ESRCH) break;
			err(1, "ioctl (SIOCGRT)");
		}
		print_route(&req);
	}
	return 0;
}

static int get_route(const char* dststr) {
	struct rtireq req, best;
	u_int32_t     dst = getaddr(dststr);
	char	      buf[16], gwbuf[16];
	int	      i, bestlen = -1, found = 0;

	for(i = 0;; i++) {
		u_int32_t mask;
		int	  len = 0;

		memset(&req, 0, sizeof(req));
		req.rt_index = i;
		if(ioctl(s, SIOCGRT, &req) < 0) break;
		mask = sin_addr(&req.rt_netmask);
		if((dst & mask) != (sin_addr(&req.rt_dst) & mask)) continue;
		while(mask) {
			len += mask & 1;
			mask >>= 1;
		}
		if(len > bestlen) {
			best	= req;
			bestlen = len;
			found	= 1;
		}
	}
	if(!found) errx(1, "%s: not in table", dststr);
	printf("   route to: %s\n", addr_str(buf, dst));
	printf("destination: %s\n", addr_str(buf, sin_addr(&best.rt_dst)));
	if(sin_addr(&best.rt_gateway) != 0) printf("    gateway: %s\n", addr_str(buf, sin_addr(&best.rt_gateway)));
	printf("    netmask: %s\n", addr_str(buf, sin_addr(&best.rt_netmask)));
	printf("  interface: %s\n", best.rt_dev);
	return 0;
}

static int add_delete(int cmd, int argc, char* argv[]) {
	struct rtireq req;
	u_int32_t     dst = 0, gw = 0, mask = 0;
	int	      host = -1, i = 0;
	const char*   dststr;
	const char*   dev = NULL;
	char	      buf[16], gwbuf[16];

	if(argc < 1) usage();
	if(strcmp(argv[0], "-host") == 0) {
		host = 1;
		i++;
	} else if(strcmp(argv[0], "-net") == 0) {
		host = 0;
		i++;
	}
	if(i >= argc) usage();
	dststr = argv[i++];
	if(strcmp(dststr, "default") == 0) {
		dst  = 0;
		mask = 0;
		host = 0;
	} else {
		dst = getaddr(dststr);
	}
	for(; i < argc; i++) {
		if(strcmp(argv[i], "-netmask") == 0 && i + 1 < argc) {
			mask = getaddr(argv[++i]);
			host = 0;
		} else if(strcmp(argv[i], "-interface") == 0 && i + 1 < argc) {
			dev = argv[++i];
		} else if(gw == 0 && dev == NULL) {
			gw = getaddr(argv[i]);
		} else {
			usage();
		}
	}
	if(host < 0) host = (dst & ~classmask(dst)) != 0;
	if(host) mask = 0xffffffff;
	else if(mask == 0 && dst != 0)
		mask = classmask(dst);

	memset(&req, 0, sizeof(req));
	fill_sin(&req.rt_dst, dst);
	fill_sin(&req.rt_gateway, gw);
	fill_sin(&req.rt_netmask, mask);
	if(gw != 0) req.rt_flags |= RTF_GATEWAY;
	if(host) req.rt_flags |= RTF_HOST;
	if(dev != NULL) strncpy(req.rt_dev, dev, IFNAMSIZ - 1);
	if(ioctl(s, cmd, &req) < 0) err(1, "ioctl (%s)", cmd == SIOCADDRT ? "SIOCADDRT" : "SIOCDELRT");
	printf("%s %s%s", cmd == SIOCADDRT ? "add" : "delete",
	       dst == 0 && mask == 0 ? "default" : host ? "host "
							: "net ",
	       dst == 0 && mask == 0 ? "" : addr_str(buf, dst));
	if(gw != 0) printf(": gateway %s", addr_str(gwbuf, gw));
	printf("\n");
	return 0;
}

int main(int argc, char* argv[]) {
	int ch;

	while((ch = getopt(argc, argv, "n")) != -1) {
		switch(ch) {
		case 'n':
			nflag = 1;
			break;
		default:
			usage();
		}
	}
	argc -= optind;
	argv += optind;
	(void)nflag; /* names are not resolved in output yet */

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if(s < 0) err(1, "socket");

	if(argc < 1 || strcmp(argv[0], "show") == 0 || strcmp(argv[0], "list") == 0) {
		if(argc > 1) usage();
		return show();
	}
	if(strcmp(argv[0], "get") == 0) {
		if(argc != 2) usage();
		return get_route(argv[1]);
	}
	if(strcmp(argv[0], "add") == 0) return add_delete(SIOCADDRT, argc - 1, argv + 1);
	if(strcmp(argv[0], "delete") == 0 || strcmp(argv[0], "del") == 0)
		return add_delete(SIOCDELRT, argc - 1, argv + 1);
	usage();
	return 1;
}
