#include <stdlib.h>
lldiv_t lldiv(long long numer, long long denom) {
	lldiv_t r;
	r.quot = numer / denom;
	r.rem  = numer % denom;
	return r;
}
