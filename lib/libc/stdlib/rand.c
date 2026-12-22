#include <stdlib.h>

extern unsigned int _seed;

int rand(void) {
	unsigned int x = _seed;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;

	_seed = x;
	return (x & RAND_MAX);
}
