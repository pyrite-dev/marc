#ifndef _LIBM_ATOMIC_H
#define _LIBM_ATOMIC_H
#include <stdint.h>
static __inline int a_clz_64(uint64_t x) {
	int n = 0;
	if(!x) return 64;
	while(!(x & 0x8000000000000000ULL)) {
		x <<= 1;
		n++;
	}
	return n;
}
#endif
