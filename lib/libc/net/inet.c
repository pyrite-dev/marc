#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

int inet_aton(const char* cp, struct in_addr* inp) {
	unsigned int parts[4];
	int	     n = 0;
	const char*  p = cp;

	if(cp == NULL) return 0;
	while(n < 4) {
		unsigned int v	    = 0;
		int	     digits = 0;

		while(*p >= '0' && *p <= '9') {
			v = v * 10 + (unsigned int)(*p - '0');
			if(v > 255) return 0;
			p++;
			digits++;
		}
		if(digits == 0) return 0;
		parts[n++] = v;
		if(*p == '.') {
			p++;
			if(n == 4) return 0;
			continue;
		}
		break;
	}
	if(*p != '\0' || n != 4) return 0;
	if(inp != NULL) {
		inp->s_addr = htonl((parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3]);
	}
	return 1;
}

u_int32_t inet_addr(const char* cp) {
	struct in_addr in;

	if(!inet_aton(cp, &in)) return INADDR_NONE;
	return in.s_addr;
}

char* inet_ntoa(struct in_addr in) {
	static char buf[16];
	u_int32_t   a = ntohl(in.s_addr);

	snprintf(buf, sizeof(buf), "%u.%u.%u.%u",
		 (a >> 24) & 0xff, (a >> 16) & 0xff, (a >> 8) & 0xff, a & 0xff);
	return buf;
}

static int inet_hexval(unsigned char c) {
	if(c - '0' < 10) return c - '0';
	c |= 32;
	if(c - 'a' < 6) return c - 'a' + 10;
	return -1;
}

const char* inet_ntop(int af, const void* src, char* dst, socklen_t size) {
	const unsigned char* a = (const unsigned char*)src;
	char		       buf[100];
	int		       i, j, max, best;

	if(src == NULL || dst == NULL) return NULL;

	switch(af) {
	case AF_INET:
		if(snprintf(dst, size, "%u.%u.%u.%u", a[0], a[1], a[2], a[3]) < (int)size) return dst;
		break;
	case AF_INET6:
		if(memcmp(a, "\0\0\0\0\0\0\0\0\0\0\xff\xff", 12) != 0) {
			snprintf(buf, sizeof(buf), "%x:%x:%x:%x:%x:%x:%x:%x",
				 256 * a[0] + a[1], 256 * a[2] + a[3],
				 256 * a[4] + a[5], 256 * a[6] + a[7],
				 256 * a[8] + a[9], 256 * a[10] + a[11],
				 256 * a[12] + a[13], 256 * a[14] + a[15]);
		} else {
			snprintf(buf, sizeof(buf), "%x:%x:%x:%x:%x:%x:%d.%d.%d.%d",
				 256 * a[0] + a[1], 256 * a[2] + a[3],
				 256 * a[4] + a[5], 256 * a[6] + a[7],
				 256 * a[8] + a[9], 256 * a[10] + a[11],
				 a[12], a[13], a[14], a[15]);
		}
		for(i = best = 0, max = 2; buf[i]; i++) {
			if(i && buf[i] != ':') continue;
			j = (int)strspn(buf + i, ":0");
			if(j > max + (best == 0)) {
				best = i;
				max  = j;
			}
		}
		if(max > 3) {
			buf[best] = buf[best + 1] = ':';
			memmove(buf + best + 2, buf + best + max, i - best - max + 1);
		}
		if((int)strlen(buf) < (int)size) {
			strcpy(dst, buf);
			return dst;
		}
		break;
	default:
		errno = EAFNOSUPPORT;
		return NULL;
	}
	errno = ENOSPC;
	return NULL;
}

int inet_pton(int af, const char* src, void* dst) {
	unsigned short ip[8];
	unsigned char* a = (unsigned char*)dst;
	int	       i, j, v, d, brk = -1, need_v4 = 0;

	if(src == NULL || dst == NULL) return 0;

	if(af == AF_INET) return inet_aton(src, (struct in_addr*)dst);
	if(af != AF_INET6) {
		errno = EAFNOSUPPORT;
		return -1;
	}

	if(*src == ':' && *++src != ':') return 0;

	for(i = 0;; i++) {
		if(src[0] == ':' && brk < 0) {
			brk = i;
			ip[i & 7] = 0;
			if(!*++src) break;
			if(i == 7) return 0;
			continue;
		}
		for(v = j = 0; j < 4 && (d = inet_hexval((unsigned char)src[j])) >= 0; j++) {
			v = 16 * v + d;
		}
		if(j == 0) return 0;
		ip[i & 7] = (unsigned short)v;
		if(!src[j] && (brk >= 0 || i == 7)) break;
		if(i == 7) return 0;
		if(src[j] != ':') {
			if(src[j] != '.' || (i < 6 && brk < 0)) return 0;
			need_v4 = 1;
			i++;
			ip[i & 7] = 0;
			break;
		}
		src += j + 1;
	}
	if(brk >= 0) {
		memmove(ip + brk + 7 - i, ip + brk, (size_t)(2 * (i + 1 - brk)));
		for(j = 0; j < 7 - i; j++) ip[brk + j] = 0;
	}
	for(j = 0; j < 8; j++) {
		*a++ = (unsigned char)(ip[j] >> 8);
		*a++ = (unsigned char)ip[j];
	}
	if(need_v4 && inet_pton(AF_INET, src, a - 4) <= 0) return 0;
	return 1;
}
