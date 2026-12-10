#include <sys/time.h>
#include <sys/times.h>
#include <sys/uaccess.h>
#include <sys/errno.h>
#include <sys/rtc.h>

#include <stddef.h>

int		       hz    = 0;
volatile unsigned long ticks = 0;

int sys_times(struct tms* buf) {
	struct tms t;

	t.tms_utime  = 0;
	t.tms_stime  = 0;
	t.tms_cutime = 0;
	t.tms_cstime = 0;

	if(buf != NULL) copyout(buf, &t, sizeof(t));

	return (int)ticks;
}

int sys_gettimeofday(struct timeval* tv, void* tzp) {
	struct timeval ktv;
	int	       error;

	if(tv == NULL) return -EFAULT;

	microtime(&ktv);

	error = copyout(tv, &ktv, sizeof(ktv));
	if(error != 0) return -error;

	return 0;
}

void microtime(struct timeval* tv) {
	unsigned long t = ticks;

	if(hz == 0) {
		tv->tv_sec  = 0;
		tv->tv_usec = 0;
		return;
	}

	tv->tv_sec  = boottime + (time_t)(t / (unsigned long)hz);
	tv->tv_usec = (long)(((unsigned long long)(t % (unsigned long)hz) * 1000000) / (unsigned long)hz);
}

unsigned long ticktime(unsigned int ms) {
	if(hz == 0) return 0;

	return (unsigned long)(((unsigned long long)hz * ms + 999) / 1000);
}
