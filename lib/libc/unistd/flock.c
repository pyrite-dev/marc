#include <sys/file.h>
#include <errno.h>

#include <sys/syscall.h>

int flock(int fd, int operation) {
	int err = _syscall(SYS_flock, fd, operation, 0, 0, 0);

	if(err < 0) {
		errno = -err;
		return -1;
	}

	return err;
}
