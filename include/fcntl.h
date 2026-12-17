#ifndef __FCNTL_H__
#define __FCNTL_H__

#include <sys/cdefs.h>
#include <sys/fcntl.h>
#include <sys/types.h>

__BEGIN_EXTERN_C__

int open(const char* pathname, int flags, ...);
int openat(int dirfd, const char* pathname, int flags, ...);
int creat(const char* pathname, mode_t mode);
int fcntl(int fd, int cmd, ...);
int flock(int fd, int operation);

__END_EXTERN_C__

#endif
