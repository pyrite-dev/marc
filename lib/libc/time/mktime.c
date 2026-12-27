#include <time.h>
#include "_tz.h"

time_t mktime(struct tm* tm) {
	long   gmtoff, gmtoff2;
	int    isdst;
	char*  abbr;
	time_t wall, t;

	if(tm == NULL) return (time_t)-1;
	wall = timegm(tm);
	if(wall == (time_t)-1) return (time_t)-1;
	__tz_lookup(wall, &gmtoff, &isdst, &abbr);
	t = wall - (time_t)gmtoff;
	__tz_lookup(t, &gmtoff2, &isdst, &abbr);
	if(gmtoff2 != gmtoff) t = wall - (time_t)gmtoff2;
	if(localtime_r(&t, tm) == NULL) return (time_t)-1;
	return t;
}
