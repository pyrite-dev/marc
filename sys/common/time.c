#include <sys/time.h>
#include <sys/times.h>
#include <sys/uaccess.h>
#include <sys/errno.h>
#include <sys/rtc.h>
#include <sys/proc.h>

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

int sys_settimeofday(const struct timeval* tv, const void* tzp) {
	struct timeval ktv;
	proc_t*	       proc;
	unsigned long  t;
	long	       usec;
	int	       error;

	(void)tzp;
	
	proc = proc_current();
	if(proc == NULL) return -ESRCH;
	if(proc->euid != 0) return -EPERM;
	if(tv == NULL) return -EFAULT;

	error = copyin(&ktv, tv, sizeof(ktv));
	if(error != 0) return -error;
	if(ktv.tv_sec < 0 || ktv.tv_usec < 0 || ktv.tv_usec >= 1000000) return -EINVAL;

	t    = ticks;
	usec = ktv.tv_usec;
	if(hz != 0) {
		usec -= (long)(((unsigned long long)(t % (unsigned long)hz) * 1000000) / (unsigned long)hz);
		boottime = ktv.tv_sec - (time_t)(t / (unsigned long)hz);
	} else {
		boottime = ktv.tv_sec;
	}
	if(usec < 0) {
		usec += 1000000;
		boottime--;
	}
	boottime_usec = usec;

	return 0;
}

void microtime(struct timeval* tv) {
	unsigned long t = ticks;

	if(hz == 0) {
		tv->tv_sec  = boottime;
		tv->tv_usec = boottime_usec;
		return;
	}

	tv->tv_sec  = boottime + (time_t)(t / (unsigned long)hz);
	tv->tv_usec = boottime_usec + (long)(((unsigned long long)(t % (unsigned long)hz) * 1000000) / (unsigned long)hz);
	if(tv->tv_usec >= 1000000) {
		tv->tv_usec -= 1000000;
		tv->tv_sec++;
	}
}

unsigned long ticktime(unsigned int ms) {
	if(hz == 0) return 0;

	return (unsigned long)(((unsigned long long)hz * ms + 999) / 1000);
}
