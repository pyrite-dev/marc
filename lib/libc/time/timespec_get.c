#include <time.h>
#include <sys/time.h>
int timespec_get(struct timespec* ts, int base) {
	struct timeval tv;
	if(ts == NULL || base != TIME_UTC) return 0;
	if(gettimeofday(&tv, NULL) != 0) return 0;
	ts->tv_sec  = tv.tv_sec;
	ts->tv_nsec = tv.tv_usec * 1000L;
	return base;
}
