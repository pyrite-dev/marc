#include <stdlib.h>
long double strtold(const char* nptr, char** endptr) {
	return (long double)strtod(nptr, endptr);
}
