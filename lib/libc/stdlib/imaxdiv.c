#include <inttypes.h>
imaxdiv_t imaxdiv(intmax_t numer, intmax_t denom) {
	imaxdiv_t r;
	r.quot = numer / denom;
	r.rem  = numer % denom;
	return r;
}
