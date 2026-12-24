#ifndef __SYS_KLOG_H__
#define __SYS_KLOG_H__

#include <sys/cdefs.h>
#include <sys/cdev.h>
#include <sys/select.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct cdevsw klog_cdevsw;

void		klog_init(void);
void		klog_wakeup(void);
int		klog_poll(int events, unsigned int pos);
struct selinfo* klog_selinfo(void);
#endif

__END_EXTERN_C__

#endif
