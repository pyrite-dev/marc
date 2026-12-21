#ifndef __SYS_MMAN_H__
#define __SYS_MMAN_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define PROT_NONE  0x00
#define PROT_READ  0x01
#define PROT_WRITE 0x02
#define PROT_EXEC  0x04

#define MAP_SHARED    0x01
#define MAP_PRIVATE   0x02
#define MAP_FIXED     0x10
#define MAP_ANON      0x1000
#define MAP_ANONYMOUS MAP_ANON

#define MAP_FAILED ((void*)-1)

#define POSIX_MADV_NORMAL     0
#define POSIX_MADV_RANDOM     1
#define POSIX_MADV_SEQUENTIAL 2
#define POSIX_MADV_WILLNEED   3
#define POSIX_MADV_DONTNEED   4

#define MADV_NORMAL     POSIX_MADV_NORMAL
#define MADV_RANDOM     POSIX_MADV_RANDOM
#define MADV_SEQUENTIAL POSIX_MADV_SEQUENTIAL
#define MADV_WILLNEED   POSIX_MADV_WILLNEED
#define MADV_DONTNEED   POSIX_MADV_DONTNEED

__BEGIN_EXTERN_C__
void* mmap(void* addr, size_t len, int prot, int flags, int fd, off_t offset);
int   munmap(void* addr, size_t len);
int   mprotect(void* addr, size_t len, int prot);
int   msync(void* addr, size_t len, int flags);
int   madvise(void* addr, size_t len, int advice);
int   posix_madvise(void* addr, size_t len, int advice);
__END_EXTERN_C__

#endif
