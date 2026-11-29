#ifndef __SYS_CDFS_H__
#define __SYS_CDFS_H__

#include <sys/cdefs.h>
#include <sys/vfs.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct vfs_ops cdfs;
#endif

__END_EXTERN_C__

#endif
