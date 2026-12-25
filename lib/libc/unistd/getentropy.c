#include <unistd.h>
#include <errno.h>
#include <sys/syscall.h>

int getentropy(void* buf, size_t len) {
	int r;

	if(len > 256) {
		errno = EINVAL;
		return -1;
	}

	r = _syscall(SYS_getentropy, (reg_t)buf, (reg_t)len, 0, 0, 0);
	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
