#ifndef __SYS_MMAN_H__
#define __SYS_MMAN_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define PROT_READ  0x1
#define PROT_WRITE 0x2
#define PROT_EXEC  0x4

struct mmap_seg {
	unsigned int vaddr;
	unsigned int offset;
	unsigned int filesz;
	unsigned int memsz;
	unsigned int prot;
};

#define MMAP_MAX_SEGS 16

__BEGIN_EXTERN_C__

#ifndef __KERNEL__
void* mmap(int fd, size_t span, const struct mmap_seg* segs, int nsegs);
int   munmap(void* addr);
#endif

__END_EXTERN_C__

#endif
