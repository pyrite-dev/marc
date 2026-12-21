#ifndef __ENDIAN_H__
#define __ENDIAN_H__

#include <sys/cdefs.h>
#include <stdint.h>

#define LITTLE_ENDIAN 1234
#define BIG_ENDIAN    4321
#define PDP_ENDIAN    3412

#ifdef __LITTLE_ENDIAN__
#define BYTE_ORDER LITTLE_ENDIAN
#else
#define BYTE_ORDER BIG_ENDIAN
#endif

static __inline uint16_t __bswap16(uint16_t x) {
	return (uint16_t)((x << 8) | (x >> 8));
}

static __inline uint32_t __bswap32(uint32_t x) {
	return ((x & 0x000000ffU) << 24) | ((x & 0x0000ff00U) << 8) |
	       ((x & 0x00ff0000U) >> 8) | ((x & 0xff000000U) >> 24);
}

static __inline uint64_t __bswap64(uint64_t x) {
	return ((x & 0x00000000000000ffULL) << 56) |
	       ((x & 0x000000000000ff00ULL) << 40) |
	       ((x & 0x0000000000ff0000ULL) << 24) |
	       ((x & 0x00000000ff000000ULL) << 8) |
	       ((x & 0x000000ff00000000ULL) >> 8) |
	       ((x & 0x0000ff0000000000ULL) >> 24) |
	       ((x & 0x00ff000000000000ULL) >> 40) |
	       ((x & 0xff00000000000000ULL) >> 56);
}

#if BYTE_ORDER == LITTLE_ENDIAN
#define htobe16(x) __bswap16(x)
#define htole16(x) ((uint16_t)(x))
#define be16toh(x) __bswap16(x)
#define le16toh(x) ((uint16_t)(x))
#define htobe32(x) __bswap32(x)
#define htole32(x) ((uint32_t)(x))
#define be32toh(x) __bswap32(x)
#define le32toh(x) ((uint32_t)(x))
#define htobe64(x) __bswap64(x)
#define htole64(x) ((uint64_t)(x))
#define be64toh(x) __bswap64(x)
#define le64toh(x) ((uint64_t)(x))
#else
#define htobe16(x) ((uint16_t)(x))
#define htole16(x) __bswap16(x)
#define be16toh(x) ((uint16_t)(x))
#define le16toh(x) __bswap16(x)
#define htobe32(x) ((uint32_t)(x))
#define htole32(x) __bswap32(x)
#define be32toh(x) ((uint32_t)(x))
#define le32toh(x) __bswap32(x)
#define htobe64(x) ((uint64_t)(x))
#define htole64(x) __bswap64(x)
#define be64toh(x) ((uint64_t)(x))
#define le64toh(x) __bswap64(x)
#endif

#define betoh16 be16toh
#define betoh32 be32toh
#define betoh64 be64toh
#define letoh16 le16toh
#define letoh32 le32toh
#define letoh64 le64toh

#endif
