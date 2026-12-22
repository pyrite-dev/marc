#include <stdlib.h>

unsigned int _seed = 1;

void srand(unsigned int seed) {
	_seed = seed ? seed : 1;
}
