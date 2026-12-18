#include "libm.h"

float __math_oflowf(uint32_t sign) {
	return __math_xflowf(sign, 1.58456325e+29f);
}
