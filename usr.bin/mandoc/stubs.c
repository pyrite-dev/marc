#include <stddef.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <zlib.h>

void* mmap(void* a, size_t l, int p, int f, int fd, off_t o) {
	(void)a;
	(void)l;
	(void)p;
	(void)f;
	(void)fd;
	(void)o;
	return MAP_FAILED;
}

int munmap(void* a, size_t l) {
	(void)a;
	(void)l;
	return -1;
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
