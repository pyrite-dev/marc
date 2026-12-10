#include <stddef.h>
#include <time.h>

#include <sys/time.h>

time_t time(time_t* t) {
	struct timeval tv;
	time_t	       now = 0;

	if(gettimeofday(&tv, NULL) == 0) now = tv.tv_sec;

	if(t != NULL) *t = now;

	return now;
}
