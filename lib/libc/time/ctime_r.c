#include <time.h>
char* ctime_r(const time_t* clock, char* buf) {
	struct tm tm;
	if(localtime_r(clock, &tm) == NULL) return NULL;
	return asctime_r(&tm, buf);
}
