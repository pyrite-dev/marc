#include <fcntl.h>
#include <errno.h>

#include <sys/syscall.h>

int fcntl(int fd, int cmd, int arg) {
	int err = _syscall(SYS_fcntl, fd, cmd, arg, 0, 0);

	if(err < 0) {
		errno = -err;
		return -1;
	}

	return err;
}
