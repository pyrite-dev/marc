#include <stddef.h>
#include <sys/mman.h>
#include <errno.h>

#include <sys/syscall.h>

void* mmap(int fd, size_t span, const struct mmap_seg* segs, int nsegs) {
	int r = _syscall(SYS_mmap, fd, (reg_t)span, (reg_t)segs, nsegs, 0);

	if(r <= 0) {
		errno = r < 0 ? -r : ENOMEM;
		return NULL;
	}

	return (void*)r;
}

int munmap(void* addr) {
	int r = _syscall(SYS_munmap, (reg_t)addr, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
