#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

void arc4random_buf(void* buf, size_t n) {
	(void)getentropy(buf, n);
}

uint32_t arc4random(void) {
	uint32_t v = 0;
	(void)getentropy(&v, sizeof(v));
	return v;
}

uint32_t arc4random_uniform(uint32_t upper_bound) {
	uint32_t r;
	uint32_t lim;

	if(upper_bound < 2) return 0;

	lim = (uint32_t)(0 - upper_bound) % upper_bound;
	do {
		r = arc4random();
	} while(r < lim);

	return r % upper_bound;
}
