#ifndef __TZ_H__
#define __TZ_H__

#include <time.h>

void __tz_lookup(time_t t, long* gmtoff, int* isdst, char** abbr);

#endif
