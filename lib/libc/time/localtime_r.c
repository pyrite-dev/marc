#include <time.h>
#include "_tz.h"

struct tm* localtime_r(const time_t* clock, struct tm* result) {
	long   gmtoff;
	int    isdst;
	char*  abbr;
	time_t local;

	if(clock == NULL || result == NULL) return NULL;
	__tz_lookup(*clock, &gmtoff, &isdst, &abbr);
	local = *clock + (time_t)gmtoff;
	if(gmtime_r(&local, result) == NULL) return NULL;
	result->tm_isdst  = isdst;
	result->tm_gmtoff = gmtoff;
	result->tm_zone	  = abbr;
	return result;
}
