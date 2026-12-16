#ifndef __SYS_PTY_H__
#define __SYS_PTY_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/cdev.h>
#include <sys/select.h>

__BEGIN_EXTERN_C__

/* opening this minor allocates a new pair (ptmx) */
#define PTY_MINOR_PTMX 0xfffe

#ifdef __KERNEL__
extern struct cdevsw pty_cdevsw;
extern struct cdevsw pty_slave_cdevsw;

void		pty_init(void);
int		pty_poll(dev_t dev, int events);
struct selinfo* pty_selinfo(dev_t dev, int write);
int		pty_fionread(dev_t dev);

/* allocate a pair and open its master; result is the master dev */
int pty_open_ptmx(dev_t* result);

/* ptyfs side: a slave node exists while its master is open */
int pty_slave_allocated(int minor);
int pty_allocated_minor(unsigned int index, int* minor);
int pty_slave_info(int minor, uid_t* uid, gid_t* gid, mode_t* mode);
int pty_slave_chmod(int minor, mode_t mode);
int pty_slave_chown(int minor, uid_t uid, gid_t gid);
#endif

__END_EXTERN_C__

#endif
