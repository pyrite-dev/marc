#ifndef __TIME_H__
#define __TIME_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/time.h>

#include <stddef.h>

#ifndef __CLOCK_T_DEFINED
#define __CLOCK_T_DEFINED
typedef long clock_t;
#endif

#define CLOCKS_PER_SEC 1000000
#define TIME_UTC       1

typedef int clockid_t;

#define CLOCK_REALTIME	0
#define CLOCK_MONOTONIC 1

struct tm {
	int   tm_sec;	 /* seconds after the minute [0, 60] */
	int   tm_min;	 /* minutes after the hour [0, 59] */
	int   tm_hour;	 /* hours since midnight [0, 23] */
	int   tm_mday;	 /* day of the month [1, 31] */
	int   tm_mon;	 /* months since January [0, 11] */
	int   tm_year;	 /* years since 1900 */
	int   tm_wday;	 /* days since Sunday [0, 6] */
	int   tm_yday;	 /* days since January 1 [0, 365] */
	int   tm_isdst;	 /* Daylight Saving Time flag */
	long  tm_gmtoff; /* offset from UTC in seconds */
	char* tm_zone;	 /* timezone abbreviation */
};

__BEGIN_EXTERN_C__

time_t	   time(time_t* t);
time_t	   mktime(struct tm* tm);
time_t	   timegm(struct tm* tm);
clock_t	   clock(void);
double	   difftime(time_t time1, time_t time0);
struct tm* localtime(const time_t* clock);
struct tm* gmtime(const time_t* clock);
struct tm* gmtime_r(const time_t* clock, struct tm* result);
struct tm* localtime_r(const time_t* clock, struct tm* result);
char*	   asctime_r(const struct tm* tm, char* buf);
char*	   ctime_r(const time_t* clock, char* buf);
char*	   asctime(const struct tm* tm);
char*	   ctime(const time_t* clock);
size_t	   strftime(char* s, size_t max, const char* format, const struct tm* tm);
int	   nanosleep(const struct timespec* req, struct timespec* rem);
int	   timespec_get(struct timespec* ts, int base);
char*	   strptime(const char* s, const char* format, struct tm* tm);

void tzset(void);

extern char* tzname[2];
extern long  timezone;
extern int   daylight;

__END_EXTERN_C__

#endif
