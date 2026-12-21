#ifndef __SYS_STAT_H__
#define __SYS_STAT_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/time.h>

struct stat {
	dev_t		st_dev;
	ino_t		st_ino;
	mode_t		st_mode;
	nlink_t		st_nlink;
	off_t		st_size;
	dev_t		st_rdev;
	uid_t		st_uid;
	gid_t		st_gid;
	struct timespec st_atimespec;
	struct timespec st_mtimespec;
	struct timespec st_ctimespec;
	u_long		st_flags;
	u_long		st_blksize;
	quad_t		st_blocks;
#define st_atime st_atimespec.tv_sec
#define st_mtime st_mtimespec.tv_sec
#define st_ctime st_ctimespec.tv_sec
#define st_atim st_atimespec
#define st_mtim st_mtimespec
#define st_ctim st_ctimespec
};

#define S_IFMT	 0170000
#define S_IFREG	 0100000
#define S_IFDIR	 0040000
#define S_IFCHR	 0020000
#define S_IFBLK	 0060000
#define S_IFIFO	 0010000
#define S_IFLNK	 0120000
#define S_IFSOCK 0140000
#define S_IFWHT	 0160000

#define S_ISUID 04000
#define S_ISGID 02000
#define S_ISVTX 01000
#define S_ISTXT 01000

#define S_ISREG(m)  (((m) & S_IFMT) == S_IFREG)
#define S_ISDIR(m)  (((m) & S_IFMT) == S_IFDIR)
#define S_ISCHR(m)  (((m) & S_IFMT) == S_IFCHR)
#define S_ISBLK(m)  (((m) & S_IFMT) == S_IFBLK)
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISLNK(m)  (((m) & S_IFMT) == S_IFLNK)
#define S_ISSOCK(m) (((m) & S_IFMT) == S_IFSOCK)
#define S_ISWHT(m)  (((m) & S_IFMT) == S_IFWHT)

#define S_IRWXU 00700
#define S_IRUSR 00400
#define S_IWUSR 00200
#define S_IXUSR 00100
#define S_IRWXG 00070
#define S_IRGRP 00040
#define S_IWGRP 00020
#define S_IXGRP 00010
#define S_IRWXO 00007
#define S_IROTH 00004
#define S_IWOTH 00002
#define S_IXOTH 00001

#define S_IREAD	 S_IRUSR
#define S_IWRITE S_IWUSR
#define S_IEXEC	 S_IXUSR

#define UF_SETTABLE  0x0000ffff
#define UF_NODUMP    0x00000001
#define UF_IMMUTABLE 0x00000002
#define UF_APPEND    0x00000004
#define UF_OPAQUE    0x00000008
#define SF_SETTABLE  0xffff0000
#define SF_ARCHIVED  0x00010000
#define SF_IMMUTABLE 0x00020000
#define SF_APPEND    0x00040000

#define DEFFILEMODE 0666

#define UTIME_NOW  ((1L << 30) - 1L)
#define UTIME_OMIT ((1L << 30) - 2L)

__BEGIN_EXTERN_C__

mode_t umask(mode_t mask);
int    stat(const char* path, struct stat* buf);
int    lstat(const char* path, struct stat* buf);
int    fstat(int fd, struct stat* buf);
int    fstatat(int dirfd, const char* path, struct stat* buf, int flags);
int    mkdir(const char* path, mode_t mode);
int    mkdirat(int dirfd, const char* path, mode_t mode);
int    mkfifo(const char* path, mode_t mode);
int    mknod(const char* path, mode_t mode, dev_t dev);
int    chmod(const char* path, mode_t mode);
int    fchmod(int fd, mode_t mode);
int    fchmodat(int dirfd, const char* path, mode_t mode, int flags);
int    fchownat(int dirfd, const char* path, uid_t uid, gid_t gid, int flags);
int    utimensat(int dirfd, const char* path, const struct timespec times[2], int flags);
int    futimens(int fd, const struct timespec times[2]);

__END_EXTERN_C__

#endif
