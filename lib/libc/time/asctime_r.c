#include <stdio.h>
#include <time.h>
#include <tzfile.h>

static const char* const wdayname[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char* const monname[]  = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

char* asctime_r(const struct tm* tm, char* buf) {
	if(tm == NULL || buf == NULL) return NULL;
	snprintf(buf, 26, "%.3s %.3s%3d %02d:%02d:%02d %d\n",
		 wdayname[tm->tm_wday % 7], monname[tm->tm_mon % 12], tm->tm_mday,
		 tm->tm_hour, tm->tm_min, tm->tm_sec, TM_YEAR_BASE + tm->tm_year);
	return buf;
}
