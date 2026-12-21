#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static uint64_t entropy_state;

static uint64_t entropy_next(void) {
	uint64_t z;

	if(entropy_state == 0) {
		struct timeval tv;
		gettimeofday(&tv, NULL);
		entropy_state = ((uint64_t)tv.tv_sec << 32) ^ (uint64_t)tv.tv_usec ^
				((uint64_t)getpid() << 16) ^ (uint64_t)(uintptr_t)&entropy_state;
		if(entropy_state == 0) entropy_state = 0x9e3779b97f4a7c15ULL;
	}

	z = (entropy_state += 0x9e3779b97f4a7c15ULL);
	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
	z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
	return z ^ (z >> 31);
}

int getentropy(void* buf, size_t len) {
	unsigned char* p = buf;
	size_t done = 0;
	int fd;

	if(len > 256) {
		errno = EIO;
		return -1;
	}

	fd = open("/dev/urandom", O_RDONLY);
	if(fd >= 0) {
		while(done < len) {
			ssize_t r = read(fd, p + done, len - done);
			if(r <= 0) break;
			done += (size_t)r;
		}
		close(fd);
	}

	while(done < len) {
		uint64_t v = entropy_next();
		size_t n = len - done;
		if(n > sizeof(v)) n = sizeof(v);
		memcpy(p + done, &v, n);
		done += n;
	}

	return 0;
}
