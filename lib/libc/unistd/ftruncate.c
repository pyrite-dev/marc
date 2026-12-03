#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int ftruncate(int fd, off_t length) {
	int r = _syscall(SYS_ftruncate, (reg_t)fd, (reg_t)length, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
