#include <time.h>
#include <sys/times.h>
#include <sys/param.h>
clock_t clock(void) {
	struct tms t;
	clock_t	   r = times(&t);
	if(r == (clock_t)-1) return (clock_t)-1;
	return (t.tms_utime + t.tms_stime) * (CLOCKS_PER_SEC / HZ);
}
