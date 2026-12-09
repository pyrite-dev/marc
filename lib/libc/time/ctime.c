#include <stdio.h>
#include <time.h>
#include <tzfile.h>

static const char* const wdayname[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char* const monname[]  = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

char* asctime(const struct tm* tm) {
	static char buf[26];

	snprintf(buf, sizeof(buf), "%.3s %.3s%3d %02d:%02d:%02d %d\n",
		 wdayname[tm->tm_wday], monname[tm->tm_mon], tm->tm_mday,
		 tm->tm_hour, tm->tm_min, tm->tm_sec, TM_YEAR_BASE + tm->tm_year);

	return buf;
}

char* ctime(const time_t* clock) {
	return asctime(localtime(clock));
}
