#include <time.h>

char* asctime(const struct tm* tm) {
	static char buf[26];
	return asctime_r(tm, buf);
}

char* ctime(const time_t* clock) {
	static char buf[26];
	return ctime_r(clock, buf);
}
