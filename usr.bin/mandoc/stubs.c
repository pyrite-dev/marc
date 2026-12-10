#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <zlib.h>

void* mmap(void* a, size_t l, int p, int f, int fd, off_t o) {
	char*	buf;
	size_t	done;
	ssize_t r;

	(void)a;
	(void)p;
	(void)f;
	if(l == 0 || fd < 0) {
		errno = EINVAL;
		return MAP_FAILED;
	}
	if((buf = malloc(l)) == NULL) {
		errno = ENOMEM;
		return MAP_FAILED;
	}
	if(o != 0 && lseek(fd, o, SEEK_SET) == -1) {
		free(buf);
		return MAP_FAILED;
	}
	done = 0;
	while(done < l) {
		if((r = read(fd, buf + done, l - done)) <= 0) {
			if(r == 0)
				errno = EIO;
			free(buf);
			return MAP_FAILED;
		}
		done += (size_t)r;
	}
	return buf;
}

int munmap(void* a, size_t l) {
	(void)l;
	free(a);
	return 0;
}

gzFile
gzopen(const char* p, const char* m) {
	(void)p;
	(void)m;
	return 0;
}

gzFile
gzdopen(int fd, const char* m) {
	(void)fd;
	(void)m;
	return 0;
}

int gzread(gzFile f, void* b, unsigned n) {
	(void)f;
	(void)b;
	(void)n;
	return -1;
}

int gzclose(gzFile f) {
	(void)f;
	return -1;
}

const char*
gzerror(gzFile f, int* e) {
	(void)f;
	if(e)
		*e = -1;
	return "no zlib";
}

const char*
zError(int e) {
	(void)e;
	return "no zlib";
}
