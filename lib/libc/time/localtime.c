#include <time.h>
#include <tzfile.h>

static struct tm tmbuf;

static const int monthdays[MONSPERYEAR] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static int isleap(int year) {
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

struct tm* gmtime(const time_t* clock) {
	time_t t    = *clock;
	long   days = (long)(t / SECSPERDAY);
	long   secs = (long)(t % SECSPERDAY);
	long   z, era, doe, yoe, y, doy, mp;
	int    year, month, i, yday;

	if(secs < 0) {
		secs += SECSPERDAY;
		days--;
	}

	tmbuf.tm_sec  = (int)(secs % SECSPERMIN);
	tmbuf.tm_min  = (int)((secs / SECSPERMIN) % MINSPERHOUR);
	tmbuf.tm_hour = (int)(secs / SECSPERHOUR);

	tmbuf.tm_wday = (int)(((days % DAYSPERWEEK) + DAYSPERWEEK + EPOCH_WDAY) % DAYSPERWEEK);

	/* Civil date from the day count (Howard Hinnant's algorithm). */
	z   = days + 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe = z - era * 146097;
	yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	y   = yoe + era * 400;
	doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	mp  = (5 * doy + 2) / 153;

	tmbuf.tm_mday = (int)(doy - (153 * mp + 2) / 5 + 1);
	month	      = (int)(mp + (mp < 10 ? 3 : -9));
	year	      = (int)(y + (month <= 2));

	tmbuf.tm_mon  = month - 1;
	tmbuf.tm_year = year - TM_YEAR_BASE;

	yday = 0;
	for(i = 0; i < month - 1; i++) {
		yday += monthdays[i];
		if(i == 1 && isleap(year)) yday++;
	}
	tmbuf.tm_yday = yday + tmbuf.tm_mday - 1;

	tmbuf.tm_isdst	= 0;
	tmbuf.tm_gmtoff = 0;
	tmbuf.tm_zone	= "UTC";

	return &tmbuf;
}

struct tm* localtime(const time_t* clock) {
	return gmtime(clock);
}
