#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

double strtod(const char* nptr, char** endptr) {
	const char* s	    = nptr;
	double	    sign    = 1.0;
	double	    val	    = 0.0;
	long	    exp10   = 0;
	long	    e	    = 0;
	int	    ndigits = 0;
	int	    nonzero = 0;
	int	    eneg    = 0;

	while(isspace(*s)) s++;

	if(*s == '-' || *s == '+') {
		if(*s == '-') sign = -1.0;
		s++;
	}

	if(strncasecmp(s, "infinity", 8) == 0) {
		if(endptr != NULL) *endptr = (char*)(s + 8);
		return sign * HUGE_VAL;
	}
	if(strncasecmp(s, "inf", 3) == 0) {
		if(endptr != NULL) *endptr = (char*)(s + 3);
		return sign * HUGE_VAL;
	}
	if(strncasecmp(s, "nan", 3) == 0) {
		union {
			unsigned long long u;
			double		   d;
		} nanu;

		if(endptr != NULL) *endptr = (char*)(s + 3);
		nanu.u = 0x7ff8000000000000ULL; /* quiet NaN */
		return sign * nanu.d;
	}

	while(isdigit(*s)) {
		if(*s != '0') nonzero = 1;
		if(ndigits < 19) val = val * 10.0 + (*s - '0');
		else
			exp10++;
		ndigits++;
		s++;
	}

	if(*s == '.') {
		s++;
		while(isdigit(*s)) {
			if(*s != '0') nonzero = 1;
			if(ndigits < 19) {
				val = val * 10.0 + (*s - '0');
				exp10--;
			}
			ndigits++;
			s++;
		}
	}

	if(ndigits == 0) {
		if(endptr != NULL) *endptr = (char*)nptr;
		return 0.0;
	}

	if(*s == 'e' || *s == 'E') {
		const char* p = s + 1;

		if(*p == '-' || *p == '+') {
			eneg = (*p == '-');
			p++;
		}
		if(isdigit(*p)) {
			while(isdigit(*p)) {
				if(e < 10000) e = e * 10 + (*p - '0');
				p++;
			}
			if(eneg) e = -e;
			exp10 += e;
			s = p;
		}
	}

	if(endptr != NULL) *endptr = (char*)s;

	while(exp10 > 0) {
		val *= 10.0;
		exp10--;
	}
	while(exp10 < 0) {
		val /= 10.0;
		exp10++;
	}

	if(val == HUGE_VAL) {
		errno = ERANGE;
		return sign * HUGE_VAL;
	}
	if(val == 0.0 && nonzero) {
		errno = ERANGE;
		return sign * 0.0;
	}

	return sign * val;
}
