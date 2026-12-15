#ifndef __SYS_PTY_H__
#define __SYS_PTY_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/cdev.h>
#include <sys/select.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct cdevsw pty_cdevsw;
extern struct cdevsw pty_slave_cdevsw;

void		pty_init(void);
int		pty_poll(dev_t dev, int events);
struct selinfo* pty_selinfo(dev_t dev, int write);
int		pty_fionread(dev_t dev);
#endif

__END_EXTERN_C__

#endif
