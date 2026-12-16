#ifndef __SYS_PTYFS_H__
#define __SYS_PTYFS_H__

#include <sys/cdefs.h>
#include <sys/vfs.h>

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
extern struct vfs_ops ptyfs;
#endif

__END_EXTERN_C__

#endif
