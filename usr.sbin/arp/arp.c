/*
 * Copyright (c) 1984, 1993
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
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *	This product includes software developed by the University of
 *	California, Berkeley and its contributors.
 * 4. Neither the name of the University nor the names of its contributors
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
#include <sys/sockio.h>

#include <net/if.h>
#include <net/if_arp.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int s = -1;
static int nflag;

static void usage(void) {
	printf("usage: arp hostname\n");
	printf("       arp -a\n");
	printf("       arp -d hostname\n");
	printf("       arp -s hostname ether_addr\n");
	printf("       arp -f filename\n");
	exit(1);
}

static int getsocket(void) {
	if(s >= 0) return 0;

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if(s < 0) {
		warn("socket");
		return -1;
	}

	return 0;
}

static int resolve(const char* host, struct in_addr* addr) {
	struct hostent* hp;

	if(inet_aton(host, addr)) return 0;

	hp = gethostbyname(host);
	if(hp == NULL) {
		warnx("%s: unknown host", host);
		return -1;
	}

	memcpy(addr, hp->h_addr, sizeof(*addr));

	return 0;
}

static int ether_aton(const char* text, unsigned char* ea) {
	int i;
	int o[6];

	i = sscanf(text, "%x:%x:%x:%x:%x:%x", &o[0], &o[1], &o[2], &o[3], &o[4], &o[5]);
	if(i != 6) {
		warnx("invalid Ethernet address '%s'", text);
		return -1;
	}

	for(i = 0; i < 6; i++) ea[i] = (unsigned char)o[i];

	return 0;
}

static void ether_print(const unsigned char* ea) {
	printf("%x:%x:%x:%x:%x:%x", ea[0], ea[1], ea[2], ea[3], ea[4], ea[5]);
}

static void print_entry(const struct arpreq* req) {
	struct sockaddr_in* sin = (struct sockaddr_in*)&req->arp_pa;
	struct in_addr	    addr = sin->sin_addr;
	char*		    host = NULL;
	struct hostent*	    hp;

	if(!nflag) {
		hp = gethostbyaddr((char*)&addr, sizeof(addr), AF_INET);
		if(hp != NULL) host = hp->h_name;
	}

	printf("%s (%s) at ", host != NULL ? host : "?", inet_ntoa(addr));

	if((req->arp_flags & ATF_COM) != 0)
		ether_print((unsigned char*)req->arp_ha.sa_data);
	else
		printf("(incomplete)");

	printf("\n");
}

static int dump(void) {
	struct arptable table;
	int		i;

	if(getsocket() != 0) return 1;

	if(ioctl(s, SIOCGARPT, &table) < 0) {
		warn("SIOCGARPT");
		return 1;
	}

	for(i = 0; i < table.count; i++) print_entry(&table.arp_entry[i]);

	return 0;
}

static int get(const char* host) {
	struct arpreq req;
	struct in_addr addr;

	if(resolve(host, &addr) != 0) return 1;
	if(getsocket() != 0) return 1;

	memset(&req, 0, sizeof(req));
	((struct sockaddr_in*)&req.arp_pa)->sin_len    = sizeof(struct sockaddr_in);
	((struct sockaddr_in*)&req.arp_pa)->sin_family = AF_INET;
	((struct sockaddr_in*)&req.arp_pa)->sin_addr   = addr;

	if(ioctl(s, SIOCGARP, &req) < 0) {
		if(errno == ENXIO) {
			printf("%s (%s) -- no entry\n", host, inet_ntoa(addr));
			return 1;
		}

		warn("SIOCGARP");
		return 1;
	}

	print_entry(&req);

	return 0;
}

static int set(const char* host, const char* ether) {
	struct arpreq req;
	struct in_addr addr;
	unsigned char  ea[6];

	if(resolve(host, &addr) != 0) return 1;
	if(ether_aton(ether, ea) != 0) return 1;
	if(getsocket() != 0) return 1;

	memset(&req, 0, sizeof(req));
	((struct sockaddr_in*)&req.arp_pa)->sin_len    = sizeof(struct sockaddr_in);
	((struct sockaddr_in*)&req.arp_pa)->sin_family = AF_INET;
	((struct sockaddr_in*)&req.arp_pa)->sin_addr   = addr;

	req.arp_ha.sa_len    = sizeof(struct sockaddr);
	req.arp_ha.sa_family = AF_LINK;
	memcpy(req.arp_ha.sa_data, ea, 6);
	req.arp_flags = ATF_INUSE | ATF_COM | ATF_PERM;

	if(ioctl(s, SIOCSARP, &req) < 0) {
		warn("SIOCSARP");
		return 1;
	}

	printf("%s (%s) at ", host, inet_ntoa(addr));
	ether_print(ea);
	printf(" permanent\n");

	return 0;
}

static int delete(const char* host) {
	struct arpreq req;
	struct in_addr addr;

	if(resolve(host, &addr) != 0) return 1;
	if(getsocket() != 0) return 1;

	memset(&req, 0, sizeof(req));
	((struct sockaddr_in*)&req.arp_pa)->sin_len    = sizeof(struct sockaddr_in);
	((struct sockaddr_in*)&req.arp_pa)->sin_family = AF_INET;
	((struct sockaddr_in*)&req.arp_pa)->sin_addr   = addr;

	if(ioctl(s, SIOCDARP, &req) < 0) {
		warn("SIOCDARP");
		return 1;
	}

	printf("%s (%s) deleted\n", host, inet_ntoa(addr));

	return 0;
}

static int file(const char* name) {
	FILE* fp;
	char  line[256];
	char  host[64];
	char  ether[64];
	int   retval = 0;

	fp = fopen(name, "r");
	if(fp == NULL) {
		warn("%s", name);
		return 1;
	}

	while(fgets(line, sizeof(line), fp) != NULL) {
		if(sscanf(line, "%63s %63s", host, ether) != 2) {
			warnx("bad line: %s", line);
			retval = 1;
			continue;
		}

		if(set(host, ether) != 0) retval = 1;
	}

	fclose(fp);

	return retval;
}

int main(int argc, char** argv) {
	int ch;

	while((ch = getopt(argc, argv, "adnsf")) != -1) {
		switch(ch) {
		case 'a':
			return dump();
		case 'd':
			if(argc < 3) usage();
			return delete(argv[2]);
		case 'n':
			nflag = 1;
			break;
		case 's':
			if(argc < 4) usage();
			return set(argv[2], argv[3]);
		case 'f':
			if(argc < 3) usage();
			return file(argv[2]);
		default:
			usage();
		}
	}

	argc -= optind;
	argv += optind;

	if(argc != 1) usage();

	return get(argv[0]);
}
