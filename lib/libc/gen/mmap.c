#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Marc has no VM; provide flat read-only/private memory mappings in malloc'd memory. */
void* mmap(void* addr, size_t len, int prot, int flags, int fd, off_t offset) {
	unsigned char* mem;
	size_t done = 0;
	off_t saved;
	int save_errno;

	if(flags & MAP_FIXED) {
		if(addr == NULL) {
			errno = EINVAL;
			return MAP_FAILED;
		}
		return addr;
	}

	if(len == 0) {
		errno = EINVAL;
		return MAP_FAILED;
	}

	mem = malloc(len);
	if(mem == NULL) return MAP_FAILED;

	/* Anonymous mappings are zero-filled. */
	memset(mem, 0, len);

	if(!(flags & MAP_ANON) && fd >= 0) {
		saved = lseek(fd, 0, SEEK_CUR);
		if(saved == (off_t)-1) saved = 0;
		if(lseek(fd, offset, SEEK_SET) == (off_t)-1) {
			save_errno = errno;
			free(mem);
			errno = save_errno;
			return MAP_FAILED;
		}

		while(done < len) {
			ssize_t r = read(fd, mem + done, len - done);
			if(r < 0) {
				if(errno == EINTR) continue;
				save_errno = errno;
				(void)lseek(fd, saved, SEEK_SET);
				free(mem);
				errno = save_errno;
				return MAP_FAILED;
			}
			if(r == 0) break;
			done += (size_t)r;
		}

		(void)lseek(fd, saved, SEEK_SET);
	}

	return mem;
}

int munmap(void* addr, size_t len) {
	free(addr);
	return 0;
}

int mprotect(void* addr, size_t len, int prot) {
	return 0;
}

int msync(void* addr, size_t len, int flags) {
	return 0;
}

int madvise(void* addr, size_t len, int advice) {
	return 0;
}

int posix_madvise(void* addr, size_t len, int advice) {
	return 0;
}
