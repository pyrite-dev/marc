#ifndef __FCNTL_H__
#define __FCNTL_H__

#include <sys/cdefs.h>
#include <sys/fcntl.h>

__BEGIN_EXTERN_C__

int open(const char* pathname, int flags);
int fcntl(int fd, int cmd, int arg);

__END_EXTERN_C__

#endif
