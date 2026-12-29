#ifndef __SYS_MOUNT_H__
#define __SYS_MOUNT_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define MFSNAMELEN 16
#define MNAMELEN   90

typedef struct fsid {
	int val[2];
} fsid_t;

struct statfs {
	short  f_type;
	short  f_flags;
	long   f_bsize;
	long   f_iosize;
	long   f_blocks;
	long   f_bfree;
	long   f_bavail;
	long   f_files;
	long   f_ffree;
	fsid_t f_fsid;
	uid_t  f_owner;
	char   f_fstypename[MFSNAMELEN];
	char   f_mntonname[MNAMELEN];
	char   f_mntfromname[MNAMELEN];
};

#define MNT_RDONLY 0x00000001

#define MNT_WAIT   1
#define MNT_NOWAIT 2

__BEGIN_EXTERN_C__

int statfs(const char* path, struct statfs* buf);
int fstatfs(int fd, struct statfs* buf);
int getfsstat(struct statfs* buf, long bufsize, int flags);
int getmntinfo(struct statfs** mntbufp, int flags);

#ifdef __KERNEL__
int sys_statfs(const char* path, struct statfs* buf);
int sys_fstatfs(int fd, struct statfs* buf);
int sys_getfsstat(struct statfs* buf, long bufsize, int flags);
#endif

__END_EXTERN_C__

#endif
