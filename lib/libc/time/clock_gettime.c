#include <time.h>
#include <sys/time.h>
#include <errno.h>

int clock_gettime(clockid_t clock_id, struct timespec* tp) {
	struct timeval tv;

	if(tp == NULL) {
		errno = EINVAL;
		return -1;
	}
	if(clock_id != CLOCK_REALTIME && clock_id != CLOCK_MONOTONIC) {
		errno = EINVAL;
		return -1;
	}
	if(gettimeofday(&tv, NULL) != 0) return -1;
	tp->tv_sec = tv.tv_sec;
	tp->tv_nsec = tv.tv_usec * 1000L;
	return 0;
}
