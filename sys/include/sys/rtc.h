#ifndef __SYS_RTC_H__
#define __SYS_RTC_H__

#include <sys/cdefs.h>
#include <sys/time.h>

struct device;

struct rtc_ops {
	int (*gettime)(struct device* self, time_t* now);
};

#ifdef __KERNEL__

extern time_t boottime;
extern long   boottime_usec;

void rtc_init(void);
int  rtc_register(struct device* dev, const struct rtc_ops* ops);
int  rtc_gettime(time_t* now);
#endif

#endif
