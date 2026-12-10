#ifndef _SHIM_MMAN_H_
#define _SHIM_MMAN_H_
#include <sys/types.h>
#define PROT_READ   0x1
#define MAP_SHARED  0x1
#define MAP_PRIVATE 0x2
#define MAP_ANON    0x4
#define MAP_FAILED  ((void*)-1)
void* mmap(void*, size_t, int, int, int, off_t);
int   munmap(void*, size_t);
#endif
