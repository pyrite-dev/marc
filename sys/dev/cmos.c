#include <sys/device.h>
#include <sys/rtc.h>
#include <sys/time.h>
#include <sys/io.h>
#include <sys/errno.h>

#include <stddef.h>

#define CMOS_INDEX 0x70
#define CMOS_DATA  0x71

#define RTC_SECONDS  0x00
#define RTC_MINUTES  0x02
#define RTC_HOURS    0x04
#define RTC_DAY	     0x07
#define RTC_MONTH    0x08
#define RTC_YEAR     0x09
#define RTC_STATUS_A 0x0a
#define RTC_STATUS_B 0x0b
#define RTC_CENTURY  0x32

#define RTC_UIP	      0x80
#define RTC_DM_BINARY 0x04
#define RTC_24H	      0x02

static unsigned char cmos_read(unsigned char reg) {
	outb(CMOS_INDEX, reg);

	return inb(CMOS_DATA);
}

static int bcd_to_bin(unsigned char value) {
	return (value & 0x0f) + ((value >> 4) & 0x0f) * 10;
}

static int leap_year(int year) {
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static unsigned long days_since_epoch(int year, int month, int day) {
	static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	unsigned long	 days	   = 0;
	int		 i;

	for(i = 1970; i < year; i++) days += 365 + leap_year(i);

	for(i = 1; i < month; i++) days += mdays[i - 1] + (i == 2 && leap_year(year));

	return days + (unsigned long)(day - 1);
}

static int cmos_gettime(struct device* self, time_t* now) {
	unsigned char sec     = 0;
	unsigned char min     = 0;
	unsigned char hour    = 0;
	unsigned char day     = 0;
	unsigned char mon     = 0;
	unsigned char year    = 0;
	unsigned char century = 0;
	unsigned char status  = 0;
	int	      year_full;
	int	      pm;
	int	      i;
	int	      tries;
	int	      binary;

	(void)self;

	for(tries = 0; tries < 3; tries++) {
		for(i = 0; i < 1000000; i++) {
			if((cmos_read(RTC_STATUS_A) & RTC_UIP) == 0) break;
		}
		if(i == 1000000) return -EIO;

		sec	= cmos_read(RTC_SECONDS);
		min	= cmos_read(RTC_MINUTES);
		hour	= cmos_read(RTC_HOURS);
		day	= cmos_read(RTC_DAY);
		mon	= cmos_read(RTC_MONTH);
		year	= cmos_read(RTC_YEAR);
		status	= cmos_read(RTC_STATUS_B);
		century = cmos_read(RTC_CENTURY);

		if((status & 0x80) != 0) continue;
		if(cmos_read(RTC_SECONDS) == sec) break;
	}

	if(tries == 3) return -EIO;

	binary = (status & RTC_DM_BINARY) != 0;
	pm     = (hour & 0x80) != 0;

	if(!binary) {
		sec  = (unsigned char)bcd_to_bin(sec);
		min  = (unsigned char)bcd_to_bin(min);
		hour = (unsigned char)bcd_to_bin(hour & 0x7f);
		day  = (unsigned char)bcd_to_bin(day);
		mon  = (unsigned char)bcd_to_bin(mon);
		year = (unsigned char)bcd_to_bin(year);
	} else {
		hour &= 0x7f;
	}

	if((status & RTC_24H) == 0) {
		if(pm && hour != 12)
			hour = (unsigned char)(hour + 12);
		else if(!pm && hour == 12)
			hour = 0;
	}

	if(century != 0 && century != 0xff) {
		int c = binary ? century : bcd_to_bin(century);

		if(c < 19 || c > 21) c = bcd_to_bin(century);
		if(c >= 19 && c <= 21)
			year_full = c * 100 + year;
		else
			year_full = year < 70 ? year + 2000 : year + 1900;
	} else {
		year_full = year < 70 ? year + 2000 : year + 1900;
	}

	if(year_full < 1970) return -EINVAL;
	if(mon < 1 || mon > 12) return -EINVAL;
	if(day < 1 || day > 31) return -EINVAL;
	if(hour > 23 || min > 59 || sec > 59) return -EINVAL;

	*now = (time_t)(days_since_epoch(year_full, mon, day) * 86400UL + (unsigned long)hour * 3600 + (unsigned long)min * 60 + sec);

	return 0;
}

static const struct rtc_ops cmos_rtc_ops = {
    cmos_gettime,
};

static int cmos_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int cmos_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	return rtc_register(self, &cmos_rtc_ops);
}

struct device_driver cmos_driver = {
    "cmos",
    cmos_match,
    cmos_attach,
    NULL,
    NULL,
    NULL};
