#include <time.h>
#include <tzfile.h>

static long fldiv(long a, long b) {
	long q = a / b;

	if(a % b != 0 && a < 0) q--;
	return q;
}

static long flmod(long a, long b) {
	long r = a % b;

	if(r < 0) r += b;
	return r;
}

time_t mktime(struct tm* tm) {
	long   year, mon, days, carry, tod, era, yoe, doy, mp, moff;
	time_t t;

	if(tm->tm_year > 100000000 || tm->tm_year < -100000000) return (time_t)-1;
	if(tm->tm_mday == -2147483647 - 1) return (time_t)-1;

	mon  = flmod(tm->tm_mon, MONSPERYEAR);
	year = (long)tm->tm_year + TM_YEAR_BASE + fldiv(tm->tm_mon, MONSPERYEAR);
	if(year > 5500000 || year < -5500000) return (time_t)-1;

	carry = fldiv(tm->tm_sec, SECSPERDAY) + fldiv(tm->tm_min, 1440) + fldiv(tm->tm_hour, HOURSPERDAY);
	tod   = flmod(tm->tm_sec, SECSPERDAY) + flmod(tm->tm_min, 1440) * SECSPERMIN + flmod(tm->tm_hour, HOURSPERDAY) * SECSPERHOUR;
	carry += tod / SECSPERDAY;
	tod %= SECSPERDAY;

	year -= mon <= 1;
	era  = fldiv(year, 400);
	yoe  = year - era * 400;
	mp   = mon + (mon > 1 ? -2 : 10);
	doy  = (153 * mp + 2) / 5;
	days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;

	moff = (long)tm->tm_mday - 1;
	if(moff > 0 && days + carry > 2147483647L - moff) return (time_t)-1;
	if(moff < 0 && days + carry < -2147483647L - 1 - moff) return (time_t)-1;
	days += carry + moff;

	if(days > 24855 || days < -24856) return (time_t)-1;
	if(days == 24855 && tod > 11647) return (time_t)-1;
	if(days == -24856) {
		if(tod < 74752) return (time_t)-1;
		t = (time_t)(-2147483647L - 1 + (tod - 74752));
	} else {
		t = (time_t)(days * SECSPERDAY + tod);
	}

	*tm = *gmtime(&t);

	return t;
}
