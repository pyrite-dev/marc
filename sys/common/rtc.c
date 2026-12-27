#include <sys/device.h>
#include <sys/rtc.h>
#include <sys/errno.h>
#include <sys/random.h>

#include <stddef.h>

static struct device*	     rtc_device;
static const struct rtc_ops* rtc_ops;

time_t boottime	     = 0;
long   boottime_usec = 0;

void rtc_init(void) {
	time_t now;

	if(rtc_gettime(&now) == 0 && now > 0) {
		boottime = now - (time_t)(hz != 0 ? ticks / (unsigned long)hz : 0);
		entropy_add(&now, sizeof(now), 0);
	}
}

int rtc_register(struct device* dev, const struct rtc_ops* ops) {
	if(dev == NULL || ops == NULL || ops->gettime == NULL) return -EINVAL;

	rtc_device = dev;
	rtc_ops	   = ops;

	return 0;
}

int rtc_gettime(time_t* now) {
	if(rtc_ops == NULL || now == NULL) return -ENODEV;

	return rtc_ops->gettime(rtc_device, now);
}
