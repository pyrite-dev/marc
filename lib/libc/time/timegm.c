#include <time.h>
time_t timegm(struct tm* tm) {
	return mktime(tm);
}
