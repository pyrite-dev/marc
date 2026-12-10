#include <time.h>
#include <sys/time.h>
#include <sys/select.h>
#include <errno.h>

int nanosleep(const struct timespec* req, struct timespec* rem) {
	struct timeval tv;
	struct timeval start, now;
	long	       sec, usec;
	int	       r;

	if(req == NULL || req->tv_sec < 0 || req->tv_nsec < 0 || req->tv_nsec >= 1000000000L) {
		errno = EINVAL;
		return -1;
	}

	tv.tv_sec  = req->tv_sec;
	tv.tv_usec = req->tv_nsec / 1000;

	if(rem != NULL) gettimeofday(&start, NULL);

	r = select(0, NULL, NULL, NULL, &tv);
	if(r == 0) return 0;
	if(r < 0 && errno == EINTR && rem != NULL) {
		gettimeofday(&now, NULL);
		sec  = req->tv_sec - (now.tv_sec - start.tv_sec);
		usec = req->tv_nsec / 1000 - (now.tv_usec - start.tv_usec);
		if(usec < 0) {
			usec += 1000000;
			sec--;
		}
		if(sec < 0) {
			sec  = 0;
			usec = 0;
		}
		rem->tv_sec  = sec;
		rem->tv_nsec = usec * 1000;
	}
	return -1;
}
