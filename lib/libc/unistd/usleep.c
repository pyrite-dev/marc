#include <unistd.h>
#include <time.h>

int usleep(unsigned int usec) {
	struct timespec req;

	req.tv_sec  = (time_t)(usec / 1000000);
	req.tv_nsec = (long)((usec % 1000000) * 1000);
	return nanosleep(&req, NULL);
}
