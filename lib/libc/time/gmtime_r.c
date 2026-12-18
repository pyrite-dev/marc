#include <time.h>
#include <tzfile.h>
#include <string.h>

static const int monthdays[MONSPERYEAR] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static int isleap(int year) {
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

struct tm* gmtime_r(const time_t* clock, struct tm* result) {
	time_t t;
	long   days, secs;
	long   z, era, doe, yoe, y, doy, mp;
	int    year, month, i, yday;

	if(clock == NULL || result == NULL) return NULL;
	t    = *clock;
	days = (long)(t / SECSPERDAY);
	secs = (long)(t % SECSPERDAY);
	if(secs < 0) {
		secs += SECSPERDAY;
		days--;
	}

	result->tm_sec	= (int)(secs % SECSPERMIN);
	result->tm_min	= (int)((secs / SECSPERMIN) % MINSPERHOUR);
	result->tm_hour = (int)(secs / SECSPERHOUR);
	result->tm_wday = (int)(((days % DAYSPERWEEK) + DAYSPERWEEK + EPOCH_WDAY) % DAYSPERWEEK);

	z   = days + 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = z - era * 146097;
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	y   = yoe + era * 400;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp  = (5 * doy + 2) / 153;

	result->tm_mday = (int)(doy - (153 * mp + 2) / 5 + 1);
	month		= (int)(mp + (mp < 10 ? 3 : -9));
	year		= (int)(y + (month <= 2));
	result->tm_mon	= month - 1;
	result->tm_year = year - TM_YEAR_BASE;

	yday = 0;
	for(i = 0; i < month - 1; i++) {
		yday += monthdays[i];
		if(i == 1 && isleap(year)) yday++;
	}
	result->tm_yday	  = yday + result->tm_mday - 1;
	result->tm_isdst  = 0;
	result->tm_gmtoff = 0;
	result->tm_zone	  = "UTC";
	return result;
}
