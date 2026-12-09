#include <stddef.h>
#include <time.h>

#include <sys/param.h>
#include <sys/times.h>

/* TODO: real time */

time_t time(time_t* t) {
	time_t now = (time_t)(times(NULL) / HZ);

	if(t != NULL) *t = now;

	return now;
}
