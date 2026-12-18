#include <math.h>
#include <stddef.h>

enum fdversion _fdlib_version = fdlibm_ieee;

int matherr(struct exception* x) {
	(void)x;
	return 0;
}

double gamma(double x) {
	return lgamma(x);
}
double gamma_r(double x, int* signgamp) {
	return lgamma_r(x, signgamp);
}

#undef isnan
#undef isinf
#undef isfinite
int isnan(double x) {
	return __fpclassify(x) == FP_NAN;
}
int isinf(double x) {
	return __fpclassify(x) == FP_INFINITE ? (x < 0 ? -1 : 1) : 0;
}
int isfinite(double x) {
	int c = __fpclassify(x);
	return c != FP_NAN && c != FP_INFINITE;
}
#undef isnanf
#undef isinff
#undef isfinitef
int isnanf(float x) {
	return __fpclassifyf(x) == FP_NAN;
}
int isinff(float x) {
	return __fpclassifyf(x) == FP_INFINITE ? (x < 0 ? -1 : 1) : 0;
}
int isfinitef(float x) {
	int c = __fpclassifyf(x);
	return c != FP_NAN && c != FP_INFINITE;
}
#undef isnanl
#undef isinfl
#undef isfinitel
int isnanl(long double x) {
	return __fpclassifyl(x) == FP_NAN;
}
int isinfl(long double x) {
	return __fpclassifyl(x) == FP_INFINITE ? (x < 0 ? -1 : 1) : 0;
}
int isfinitel(long double x) {
	int c = __fpclassifyl(x);
	return c != FP_NAN && c != FP_INFINITE;
}
