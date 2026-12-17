#ifndef _PKG_ENDIAN_COMPAT_H_
#define _PKG_ENDIAN_COMPAT_H_
#include <stdint.h>
static uint32_t be32dec(const void *pp) {
    const unsigned char *p = (const unsigned char *)pp;
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}
static void be32enc(void *pp, uint32_t x) {
    unsigned char *p = (unsigned char *)pp;
    p[0] = (x >> 24) & 0xff; p[1] = (x >> 16) & 0xff;
    p[2] = (x >> 8) & 0xff; p[3] = x & 0xff;
}
static uint64_t be64dec(const void *pp) {
    const unsigned char *p = (const unsigned char *)pp;
    return ((uint64_t)p[0] << 56) | ((uint64_t)p[1] << 48) |
           ((uint64_t)p[2] << 40) | ((uint64_t)p[3] << 32) |
           ((uint64_t)p[4] << 24) | ((uint64_t)p[5] << 16) |
           ((uint64_t)p[6] << 8) | (uint64_t)p[7];
}
static void be64enc(void *pp, uint64_t x) {
    unsigned char *p = (unsigned char *)pp;
    int i;
    for (i = 0; i < 8; i++) p[i] = (x >> (56 - 8 * i)) & 0xff;
}
static uint64_t htobe64(uint64_t x) {
    return ((uint64_t)(x & 0xff) << 56) | ((uint64_t)((x >> 8) & 0xff) << 48) |
           ((uint64_t)((x >> 16) & 0xff) << 40) | ((uint64_t)((x >> 24) & 0xff) << 32) |
           ((uint64_t)((x >> 32) & 0xff) << 24) | ((uint64_t)((x >> 40) & 0xff) << 16) |
           ((uint64_t)((x >> 48) & 0xff) << 8) | ((uint64_t)((x >> 56) & 0xff));
}
#endif
