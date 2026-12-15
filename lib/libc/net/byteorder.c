#include <netinet/in.h>

u_int32_t htonl(u_int32_t value) {
	return ((value & 0x000000ffUL) << 24) | ((value & 0x0000ff00UL) << 8) | ((value & 0x00ff0000UL) >> 8) |
	       ((value & 0xff000000UL) >> 24);
}

u_int32_t ntohl(u_int32_t value) {
	return htonl(value);
}

u_int16_t htons(u_int16_t value) {
	return (u_int16_t)(((value & 0x00ffU) << 8) | ((value & 0xff00U) >> 8));
}

u_int16_t ntohs(u_int16_t value) {
	return htons(value);
}
