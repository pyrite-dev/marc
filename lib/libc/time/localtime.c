#include <time.h>

static struct tm tmbuf;

struct tm* gmtime(const time_t* clock) {
	return gmtime_r(clock, &tmbuf);
}

struct tm* localtime(const time_t* clock) {
	return localtime_r(clock, &tmbuf);
}
