#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ctype.h>
#include <stdio.h>

u_int32_t inet_addr(const char* cp) {
	struct in_addr val;

	if(inet_aton(cp, &val)) return val.s_addr;

	return INADDR_NONE;
}

int inet_aton(const char* cp, struct in_addr* addr) {
	u_long	      val;
	u_long	      base;
	u_long	      n;
	char	      c;
	u_int	      parts[4];
	u_int*	      pp = parts;

	for(;;) {
		val  = 0;
		base = 10;

		if(*cp == '0') {
			if(*++cp == 'x' || *cp == 'X')
				base = 16, cp++;
			else
				base = 8;
		}

		while((c = *cp) != '\0') {
			if(isascii(c) && isdigit(c)) {
				val = (val * base) + (u_long)(c - '0');
				cp++;
				continue;
			}

			if(base == 16 && isascii(c) && isxdigit(c)) {
				val = (val << 4) + (u_long)(c + 10 - (islower(c) ? 'a' : 'A'));
				cp++;
				continue;
			}

			break;
		}

		if(*cp == '.') {
			if(pp >= parts + 3 || val > 0xff) return 0;
			*pp++ = (u_int)val;
			cp++;
		} else {
			break;
		}
	}

	if(*cp && (!isascii(*cp) || !isspace(*cp))) return 0;

	n = (u_long)(pp - parts + 1);

	switch(n) {
	case 1:
		break;
	case 2:
		if(val > 0xffffff) return 0;
		val |= (u_long)parts[0] << 24;
		break;
	case 3:
		if(val > 0xffff) return 0;
		val |= ((u_long)parts[0] << 24) | ((u_long)parts[1] << 16);
		break;
	case 4:
		if(val > 0xff) return 0;
		val |= ((u_long)parts[0] << 24) | ((u_long)parts[1] << 16) | ((u_long)parts[2] << 8);
		break;
	default:
		return 0;
	}

	if(addr != NULL) addr->s_addr = htonl(val);

	return 1;
}

char* inet_ntoa(struct in_addr in) {
	static char b[18];
	unsigned char* p = (unsigned char*)&in;

	snprintf(b, sizeof(b), "%d.%d.%d.%d", p[0], p[1], p[2], p[3]);

	return b;
}

u_int32_t inet_network(const char* cp) {
	u_long val;
	u_long base;
	u_long n;
	char   c;
	u_long parts[4];
	u_long* pp = parts;
	int    i;

again:
	val  = 0;
	base = 10;

	if(*cp == '0') base = 8, cp++;
	if(*cp == 'x' || *cp == 'X') base = 16, cp++;

	while((c = *cp) != '\0') {
		if(isdigit(c)) {
			val = (val * base) + (u_long)(c - '0');
			cp++;
			continue;
		}

		if(base == 16 && isxdigit(c)) {
			val = (val << 4) + (u_long)(c + 10 - (islower(c) ? 'a' : 'A'));
			cp++;
			continue;
		}

		break;
	}

	if(*cp == '.') {
		if(pp >= parts + 4) return INADDR_NONE;
		*pp++ = val;
		cp++;
		goto again;
	}

	if(*cp && !isspace(*cp)) return INADDR_NONE;

	*pp++ = val;
	n      = (u_long)(pp - parts);

	if(n > 4) return INADDR_NONE;

	for(val = 0, i = 0; i < (int)n; i++) {
		val <<= 8;
		val |= parts[i] & 0xff;
	}

	return val;
}

struct in_addr inet_makeaddr(u_int32_t net, u_int32_t host) {
	u_long		   addr;
	struct in_addr result;

	if(net < 128)
		addr = (net << IN_CLASSA_NSHIFT) | (host & IN_CLASSA_HOST);
	else if(net < 65536)
		addr = (net << IN_CLASSB_NSHIFT) | (host & IN_CLASSB_HOST);
	else if(net < 16777216UL)
		addr = (net << IN_CLASSC_NSHIFT) | (host & IN_CLASSC_HOST);
	else
		addr = net | host;

	result.s_addr = htonl(addr);

	return result;
}

u_int32_t inet_lnaof(struct in_addr in) {
	u_long i = ntohl(in.s_addr);

	if(IN_CLASSA(i))
		return i & IN_CLASSA_HOST;
	else if(IN_CLASSB(i))
		return i & IN_CLASSB_HOST;
	else
		return i & IN_CLASSC_HOST;
}

u_int32_t inet_netof(struct in_addr in) {
	u_long i = ntohl(in.s_addr);

	if(IN_CLASSA(i))
		return (i & IN_CLASSA_NET) >> IN_CLASSA_NSHIFT;
	else if(IN_CLASSB(i))
		return (i & IN_CLASSB_NET) >> IN_CLASSB_NSHIFT;
	else
		return (i & IN_CLASSC_NET) >> IN_CLASSC_NSHIFT;
}
