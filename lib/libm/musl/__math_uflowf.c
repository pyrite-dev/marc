#include "libm.h"

float __math_uflowf(uint32_t sign) {
	return __math_xflowf(sign, 2.52435490e-29f);
}
