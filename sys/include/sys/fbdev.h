#ifndef __SYS_FBDEV_H__
#define __SYS_FBDEV_H__

#include <sys/cdefs.h>
#include <sys/cdev.h>
#include <sys/device.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct cdevsw fb_cdevsw;

struct fb_transport;
void fb_register(struct device* fb, struct fb_transport* transport);
#endif

__END_EXTERN_C__

#endif
