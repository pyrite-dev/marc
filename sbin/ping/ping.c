/*
 * Copyright (c) 1989, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * This code is derived from software contributed to Berkeley by
 * Mike Muuss.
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
 *			P I N G . C
 *
 * Using the InterNet Control Message Protocol (ICMP) "ECHO" facility,
 * measure round-trip-delays and packet loss across network paths.
 *
 * Author -
 *	Mike Muuss
 *	U. S. Army Ballistic Research Laboratory
 *	December, 1983
 *
 * Status -
 *	Public Domain.  Distribution Unlimited.
 * Bugs -
 *	More statistics could always be gathered.
 *	This program has to run SUID to ROOT to access the ICMP socket.
 */

#include <sys/param.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>

#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <arpa/inet.h>
#include <netdb.h>

#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define DEFDATALEN (64 - 8) /* default data length */
#define MAXIPLEN   60
#define MAXICMPLEN 76
#define MAXPACKET  (65536 - 60 - 8) /* max packet size */
#define MAXWAIT	   10		    /* max seconds to wait for response */

/* ICMP data follows the 8-byte header; struct icmp has no data member. */
#define ICMP_DATA(icp) ((u_char*)(icp) + ICMP_MINLEN)

#define A(bit)	 rcvd_tbl[(bit) >> 3]  /* identify byte in array */
#define B(bit)	 (1 << ((bit) & 0x07)) /* identify bit in byte */
#define SET(bit) (A(bit) |= B(bit))
#define CLR(bit) (A(bit) &= (~B(bit)))
#define TST(bit) (A(bit) & B(bit))

/* various options */
static int options;
#define F_FLOOD	       0x001
#define F_INTERVAL     0x002
#define F_NUMERIC      0x004
#define F_PINGFILLED   0x008
#define F_QUIET	       0x010
#define F_SO_DEBUG     0x040
#define F_SO_DONTROUTE 0x080
#define F_VERBOSE      0x100

/*
 * MAX_DUP_CHK is the number of bits in received table, i.e. the maximum
 * number of received sequence numbers we can keep track of.  Change 128
 * to 8192 for complete accuracy...
 */
#define MAX_DUP_CHK (8 * 128)
static int  mx_dup_ck = MAX_DUP_CHK;
static char rcvd_tbl[MAX_DUP_CHK / 8];

static struct sockaddr_in whereto; /* who to ping */
static int		  datalen = DEFDATALEN;
static int		  s; /* socket file descriptor */
static u_char		  outpack[MAXPACKET];
static char		  BSPACE = '\b'; /* characters written for flood */
static char		  DOT	 = '.';
static char*		  hostname;
static int		  ident; /* process id to identify our packets */

/* counters */
static long npackets;	  /* max packets to transmit */
static long nreceived;	  /* # of packets we got back */
static long nrepeats;	  /* # of duplicates */
static long ntransmitted; /* sequence # for outbound packets = #sent */
static int  interval = 1; /* interval between packets */

/* timing */
static int    timing;		  /* flag to do timing */
static double tmin = 999999999.0; /* minimum round trip time */
static double tmax = 0.0;	  /* maximum round trip time */
static double tsum = 0.0;	  /* sum of all times, for doing average */

static void  catcher(int sig);
static void  finish(int sig);
static void  pinger(void);
static void  pr_pack(char* buf, int cc, struct sockaddr_in* from);
static void  pr_icmph(struct icmp* icp);
static char* pr_addr(u_int32_t l);
static int   in_cksum(u_short* addr, int len);
static void  tvsub(struct timeval* out, struct timeval* in);
static void  fill(char* bp, char* patp);
static void  print_ms(double ms);
static void  usage(void);

int main(int argc, char* argv[]) {
	struct timeval	timeout;
	struct hostent* hp;
	int		ch, hold, packlen, preload, i;
	u_char*		datap;
	u_char*		packet;
	char*		target;
	char		hnamebuf[MAXHOSTNAMELEN];

	preload = 0;
	datap	= &outpack[8 + sizeof(struct timeval)];
	while((ch = getopt(argc, argv, "c:dfi:l:np:qrs:v")) != -1)
		switch(ch) {
		case 'c':
			npackets = atoi(optarg);
			if(npackets <= 0) {
				fprintf(stderr,
					"ping: bad number of packets to transmit.\n");
				exit(1);
			}
			break;
		case 'd':
			options |= F_SO_DEBUG;
			break;
		case 'f':
			if(getuid()) {
				fprintf(stderr, "ping: %s\n", strerror(EPERM));
				exit(1);
			}
			options |= F_FLOOD;
			setbuf(stdout, NULL);
			break;
		case 'i': /* wait between sending packets */
			interval = atoi(optarg);
			if(interval <= 0) {
				fprintf(stderr,
					"ping: bad timing interval.\n");
				exit(1);
			}
			options |= F_INTERVAL;
			break;
		case 'l':
			preload = atoi(optarg);
			if(preload < 0) {
				fprintf(stderr, "ping: bad preload value.\n");
				exit(1);
			}
			break;
		case 'n':
			options |= F_NUMERIC;
			break;
		case 'p': /* fill buffer with user pattern */
			options |= F_PINGFILLED;
			fill((char*)datap, optarg);
			break;
		case 'q':
			options |= F_QUIET;
			break;
		case 'r':
			options |= F_SO_DONTROUTE;
			break;
		case 's': /* size of packet to send */
			datalen = atoi(optarg);
			if(datalen > MAXPACKET) {
				fprintf(stderr, "ping: packet size too large.\n");
				exit(1);
			}
			if(datalen <= 0) {
				fprintf(stderr, "ping: illegal packet size.\n");
				exit(1);
			}
			break;
		case 'v':
			options |= F_VERBOSE;
			break;
		default:
			usage();
		}
	argc -= optind;
	argv += optind;

	if(argc != 1) usage();
	target = *argv;

	memset(&whereto, 0, sizeof(whereto));
	whereto.sin_len	   = sizeof(whereto);
	whereto.sin_family = AF_INET;
	if(inet_aton(target, &whereto.sin_addr))
		hostname = target;
	else {
		hp = gethostbyname(target);
		if(hp == NULL || hp->h_addr_list[0] == NULL) {
			fprintf(stderr, "ping: unknown host %s\n", target);
			exit(1);
		}
		whereto.sin_family = hp->h_addrtype;
		memcpy(&whereto.sin_addr, hp->h_addr_list[0], hp->h_length);
		strncpy(hnamebuf, hp->h_name, sizeof(hnamebuf) - 1);
		hnamebuf[sizeof(hnamebuf) - 1] = '\0';
		hostname		       = hnamebuf;
	}

	if((options & F_FLOOD) && (options & F_INTERVAL)) {
		fprintf(stderr, "ping: -f and -i incompatible options.\n");
		exit(1);
	}

	if(datalen >= (int)sizeof(struct timeval)) /* can we time transfer */
		timing = 1;
	packlen = datalen + MAXIPLEN + MAXICMPLEN;
	packet	= malloc(packlen);
	if(packet == NULL) {
		fprintf(stderr, "ping: out of memory.\n");
		exit(1);
	}
	if(!(options & F_PINGFILLED))
		for(i = 8; i < datalen; ++i) *datap++ = i;

	ident = getpid() & 0xFFFF;

	if((s = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP)) < 0) {
		perror("ping: socket");
		exit(1);
	}
	hold = 1;
	if(options & F_SO_DEBUG)
		setsockopt(s, SOL_SOCKET, SO_DEBUG, &hold, sizeof(hold));
	if(options & F_SO_DONTROUTE)
		setsockopt(s, SOL_SOCKET, SO_DONTROUTE, &hold, sizeof(hold));

	hold = 48 * 1024;
	setsockopt(s, SOL_SOCKET, SO_RCVBUF, &hold, sizeof(hold));

	printf("PING %s (%s): %d data bytes\n", hostname,
	       inet_ntoa(whereto.sin_addr), datalen);

	signal(SIGINT, finish);
	signal(SIGALRM, catcher);

	while(preload-- > 0) /* fire off them quickies */
		pinger();

	if(!(options & F_FLOOD)) catcher(0); /* start things going */

	for(;;) {
		struct sockaddr_in from;
		socklen_t	   fromlen;
		int		   cc;

		if(options & F_FLOOD) {
			fd_set fds;

			pinger();
			timeout.tv_sec	= 0;
			timeout.tv_usec = 10000;
			FD_ZERO(&fds);
			FD_SET(s, &fds);
			if(select(s + 1, &fds, NULL, NULL, &timeout) < 1)
				continue;
		}
		fromlen = sizeof(from);
		cc	= recvfrom(s, packet, packlen, 0,
				   (struct sockaddr*)&from, &fromlen);
		if(cc < 0) {
			if(errno == EINTR) continue;
			perror("ping: recvfrom");
			continue;
		}
		pr_pack((char*)packet, cc, &from);
		if(npackets && nreceived >= npackets) break;
	}
	finish(0);
	return 0;
}

/*
 * catcher --
 *	This routine causes another PING to be transmitted, and then
 * schedules another SIGALRM for 1 second from now.
 *
 * bug --
 *	Our sense of time will slowly skew (i.e., packets will not be
 * launched exactly at 1-second intervals).  This does not affect the
 * quality of the delay and loss statistics.
 */
static void catcher(int sig) {
	int waittime;

	(void)sig;
	pinger();
	signal(SIGALRM, catcher);
	if(!npackets || ntransmitted < npackets)
		alarm(interval);
	else {
		if(nreceived) {
			waittime = 2 * tmax / 1000;
			if(!waittime) waittime = 1;
		} else
			waittime = MAXWAIT;
		signal(SIGALRM, finish);
		alarm(waittime);
	}
}

/*
 * pinger --
 *	Compose and transmit an ICMP ECHO REQUEST packet.  The IP packet
 * will be added on by the kernel.  The ID field is our UNIX process ID,
 * and the sequence number is an ascending integer.  The first 8 bytes
 * of the data portion are used to hold a UNIX "timeval" struct in VAX
 * byte-order, to compute the round-trip time.
 */
static void pinger(void) {
	struct icmp* icp;
	int	     cc, i;

	icp		= (struct icmp*)outpack;
	icp->icmp_type	= ICMP_ECHO;
	icp->icmp_code	= 0;
	icp->icmp_cksum = 0;
	icp->icmp_seq	= ntransmitted++;
	icp->icmp_id	= ident; /* ID */

	CLR(icp->icmp_seq % mx_dup_ck);

	if(timing)
		gettimeofday((struct timeval*)&outpack[8], NULL);

	cc = datalen + 8; /* skips ICMP portion */

	/* compute ICMP checksum here */
	icp->icmp_cksum = in_cksum((u_short*)icp, cc);

	i = sendto(s, outpack, cc, 0, (struct sockaddr*)&whereto,
		   sizeof(whereto));

	if(i < 0 || i != cc) {
		if(i < 0) perror("ping: sendto");
		printf("ping: wrote %s %d chars, ret=%d\n", hostname, cc, i);
	}
	if(!(options & F_QUIET) && (options & F_FLOOD))
		write(STDOUT_FILENO, &DOT, 1);
}

/*
 * pr_pack --
 *	Print out the packet, if it came from us.  This logic is necessary
 * because ALL readers of the ICMP socket get a copy of ALL ICMP packets
 * which arrive ('tis only fair).  This permits multiple copies of this
 * program to be run without having intermingled output (or statistics!).
 */
static void pr_pack(char* buf, int cc, struct sockaddr_in* from) {
	struct icmp*   icp;
	struct ip*     ip;
	struct timeval tv;
	double	       triptime = 0;
	int	       hlen, dupflag, i;
	u_char*	       cp;
	u_char*	       dp;

	gettimeofday(&tv, NULL);

	/* Check the IP header */
	ip   = (struct ip*)buf;
	hlen = IP_HL(ip) << 2;
	if(cc < hlen + ICMP_MINLEN) {
		if(options & F_VERBOSE)
			fprintf(stderr,
				"ping: packet too short (%d bytes) from %s\n",
				cc, inet_ntoa(from->sin_addr));
		return;
	}

	/* Now the ICMP part */
	cc -= hlen;
	icp = (struct icmp*)(buf + hlen);
	if(icp->icmp_type == ICMP_ECHOREPLY) {
		if(icp->icmp_id != ident) return; /* 'Twas not our ECHO */
		++nreceived;
		if(timing) {
			tvsub(&tv, (struct timeval*)ICMP_DATA(icp));
			triptime = ((double)tv.tv_sec) * 1000.0 +
				   ((double)tv.tv_usec) / 1000.0;
			tsum += triptime;
			if(triptime < tmin) tmin = triptime;
			if(triptime > tmax) tmax = triptime;
		}

		if(TST(icp->icmp_seq % mx_dup_ck)) {
			++nrepeats;
			--nreceived;
			dupflag = 1;
		} else {
			SET(icp->icmp_seq % mx_dup_ck);
			dupflag = 0;
		}

		if(options & F_QUIET) return;

		if(options & F_FLOOD)
			write(STDOUT_FILENO, &BSPACE, 1);
		else {
			printf("%d bytes from %s: icmp_seq=%u", cc,
			       inet_ntoa(from->sin_addr), icp->icmp_seq);
			printf(" ttl=%d", ip->ip_ttl);
			if(timing) {
				printf(" time=");
				print_ms(triptime);
				printf(" ms");
			}
			if(dupflag) printf(" (DUP!)");
			/* check the data */
			cp = &ICMP_DATA(icp)[8];
			dp = &outpack[8 + sizeof(struct timeval)];
			for(i = 8; i < datalen; ++i, ++cp, ++dp) {
				if(*cp != *dp) {
					printf("\nwrong data byte #%d should be 0x%x but was 0x%x",
					       i, *dp, *cp);
					cp = ICMP_DATA(icp);
					for(i = 8; i < datalen; ++i, ++cp) {
						if((i % 32) == 8)
							printf("\n\t");
						printf("%x ", *cp);
					}
					break;
				}
			}
		}
	} else {
		/* We've got something other than an ECHOREPLY */
		if(!(options & F_VERBOSE)) return;
		printf("%d bytes from %s: ", cc,
		       pr_addr(from->sin_addr.s_addr));
		pr_icmph(icp);
	}

	if(!(options & F_FLOOD)) {
		putchar('\n');
		fflush(stdout);
	}
}

/*
 * in_cksum --
 *	Checksum routine for Internet Protocol family headers (C Version)
 */
static int in_cksum(u_short* addr, int len) {
	int	 nleft	= len;
	u_short* w	= addr;
	int	 sum	= 0;
	u_short	 answer = 0;

	/*
	 * Our algorithm is simple, using a 32 bit accumulator (sum), we add
	 * sequential 16 bit words to it, and at the end, fold back all the
	 * carry bits from the top 16 bits into the lower 16 bits.
	 */
	while(nleft > 1) {
		sum += *w++;
		nleft -= 2;
	}

	/* mop up an odd byte, if necessary */
	if(nleft == 1) {
		*(u_char*)(&answer) = *(u_char*)w;
		sum += answer;
	}

	/* add back carry outs from top 16 bits to low 16 bits */
	sum = (sum >> 16) + (sum & 0xffff); /* add hi 16 to low 16 */
	sum += (sum >> 16);		    /* add carry */
	answer = ~sum;			    /* truncate to 16 bits */
	return answer;
}

/*
 * tvsub --
 *	Subtract 2 timeval structs:  out = out - in.  Out is assumed to
 * be >= in.
 */
static void tvsub(struct timeval* out, struct timeval* in) {
	if((out->tv_usec -= in->tv_usec) < 0) {
		--out->tv_sec;
		out->tv_usec += 1000000;
	}
	out->tv_sec -= in->tv_sec;
}

/*
 * finish --
 *	Print out statistics, and give up.
 */
static void finish(int sig) {
	int i;

	(void)sig;
	signal(SIGINT, SIG_IGN);
	putchar('\n');
	fflush(stdout);
	printf("--- %s ping statistics ---\n", hostname);
	printf("%ld packets transmitted, ", ntransmitted);
	printf("%ld packets received, ", nreceived);
	if(nrepeats) printf("+%ld duplicates, ", nrepeats);
	if(ntransmitted)
		if(nreceived > ntransmitted)
			printf("-- somebody's printing up packets!");
		else
			printf("%d%% packet loss",
			       (int)(((ntransmitted - nreceived) * 100) /
				     ntransmitted));
	putchar('\n');
	if(nreceived && timing) {
		/* Only display average to microseconds */
		i = 1000.0 * tsum / (nreceived + nrepeats);
		printf("round-trip min/avg/max = ");
		print_ms(tmin);
		putchar('/');
		print_ms(((double)i) / 1000.0);
		putchar('/');
		print_ms(tmax);
		printf(" ms\n");
	}
	exit(nreceived == 0);
}

/*
 * pr_icmph --
 *	Print a descriptive string about an ICMP header.
 */
static void pr_icmph(struct icmp* icp) {
	switch(icp->icmp_type) {
	case ICMP_ECHOREPLY:
		printf("Echo Reply\n");
		break;
	case ICMP_UNREACH:
		switch(icp->icmp_code) {
		case ICMP_UNREACH_PORT:
			printf("Destination Port Unreachable\n");
			break;
		default:
			printf("Dest Unreachable, Bad Code: %d\n",
			       icp->icmp_code);
			break;
		}
		break;
	case ICMP_ECHO:
		printf("Echo Request\n");
		break;
	case ICMP_TIMXCEED:
		printf("Time to live exceeded\n");
		break;
	default:
		printf("Bad ICMP type: %d\n", icp->icmp_type);
	}
}

/*
 * pr_addr --
 *	Return an ascii host address as a dotted quad and optionally with
 * a hostname.
 */
static char* pr_addr(u_int32_t l) {
	struct hostent* hp;
	static char	buf[80];
	struct in_addr	in;

	in.s_addr = l;
	if((options & F_NUMERIC) ||
	   !(hp = gethostbyaddr((const char*)&l, 4, AF_INET)))
		sprintf(buf, "%s", inet_ntoa(in));
	else
		sprintf(buf, "%s (%s)", hp->h_name, inet_ntoa(in));
	return buf;
}

static void fill(char* bp, char* patp) {
	int   ii, jj, kk;
	int   pat[16];
	char* cp;

	for(cp = patp; *cp; cp++)
		if(!isxdigit((unsigned char)*cp)) {
			fprintf(stderr,
				"ping: patterns must be specified as hex digits.\n");
			exit(1);
		}
	ii = sscanf(patp,
		    "%2x%2x%2x%2x%2x%2x%2x%2x%2x%2x%2x%2x%2x%2x%2x%2x",
		    &pat[0], &pat[1], &pat[2], &pat[3], &pat[4], &pat[5],
		    &pat[6], &pat[7], &pat[8], &pat[9], &pat[10], &pat[11],
		    &pat[12], &pat[13], &pat[14], &pat[15]);

	if(ii > 0)
		for(kk = 0;
		    kk <= MAXPACKET - (8 + (int)sizeof(struct timeval) + ii);
		    kk += ii)
			for(jj = 0; jj < ii; ++jj) bp[jj + kk] = pat[jj];
	if(!(options & F_QUIET)) {
		printf("PATTERN: 0x");
		for(jj = 0; jj < ii; ++jj) printf("%02x", bp[jj] & 0xFF);
		printf("\n");
	}
}

static void usage(void) {
	fprintf(stderr,
		"usage: ping [-dfnqrv] [-c count] [-i wait] [-l preload]\n"
		"\t[-p pattern] [-s packetsize] host\n");
	exit(1);
}

/* pcc printf has no working %g; format milliseconds as integers. */
static void print_ms(double ms) {
	long us = (long)(ms * 1000.0 + 0.5);

	printf("%ld.%03ld", us / 1000, us % 1000);
}
