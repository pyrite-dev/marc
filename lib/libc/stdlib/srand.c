#include <stdlib.h>

unsigned int _seed = 0;

void srand(unsigned int seed) {
	_seed = seed;
}
