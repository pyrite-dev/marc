#include <time.h>
struct tm* localtime_r(const time_t* clock, struct tm* result) {
	return gmtime_r(clock, result);
}
