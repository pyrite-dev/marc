#include "libm.h"

#if LDBL_MANT_DIG == 53 && LDBL_MAX_EXP == 1024
long double hypotl(long double x, long double y) {
	return hypot(x, y);
}
#elif (LDBL_MANT_DIG == 64 || LDBL_MANT_DIG == 113) && LDBL_MAX_EXP == 16384
#if LDBL_MANT_DIG == 64
#define SPLIT (4.294967296000000000000e+9l + 1)
#elif LDBL_MANT_DIG == 113
#define SPLIT (1.441151880758558720000e+17l + 1)
#endif

static void sq(long double* hi, long double* lo, long double x) {
	long double xh, xl, xc;
	xc  = x * SPLIT;
	xh  = x - xc + xc;
	xl  = x - xh;
	*hi = x * x;
	*lo = xh * xh - *hi + 2 * xh * xl + xl * xl;
}

long double hypotl(long double x, long double y) {
	union ldshape ux = {x}, uy = {y};
	int	      ex, ey;
	long double   hx, lx, hy, ly, z;

	ux.i.se &= 0x7fff;
	uy.i.se &= 0x7fff;
	if(ux.i.se < uy.i.se) {
		ex = uy.i.se;
		ey = ux.i.se;
		x  = uy.f;
		y  = ux.f;
	} else {
		ex = ux.i.se;
		ey = uy.i.se;
		x  = ux.f;
		y  = uy.f;
	}

	if(ex == 0x7fff && isinf(y))
		return y;
	if(ex == 0x7fff || y == 0)
		return x;
	if(ex - ey > LDBL_MANT_DIG)
		return x + y;

	z = 1;
	if(ex > 0x3fff + 8000) {
		z = 1.995063116880758384884e+3010l;
		x *= 5.012372749206452009298e-3011l;
		y *= 5.012372749206452009298e-3011l;
	} else if(ey < 0x3fff - 8000) {
		z = 5.012372749206452009298e-3011l;
		x *= 1.995063116880758384884e+3010l;
		y *= 1.995063116880758384884e+3010l;
	}
	sq(&hx, &lx, x);
	sq(&hy, &ly, y);
	return z * sqrtl(ly + lx + hy + hx);
}
#endif
