#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include <stddef.h>
#include <stdio.h>
#include <string.h>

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

const char* inet_ntop(int af, const void* src, char* dst, socklen_t size) {
	struct in_addr in;
	char*	       s;

	if(af != AF_INET || src == NULL || dst == NULL || size < 16) return NULL;
	memcpy(&in, src, sizeof(in));
	s = inet_ntoa(in);
	strcpy(dst, s);
	return dst;
}

int inet_pton(int af, const char* src, void* dst) {
	if(af != AF_INET) return -1;
	return inet_aton(src, (struct in_addr*)dst);
}
