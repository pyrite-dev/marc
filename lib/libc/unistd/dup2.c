#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

int dup2(int oldfd, int newfd) {
	int err = _syscall(SYS_dup2, oldfd, newfd, 0, 0, 0);

	if(err < 0) {
		errno = -err;
		return -1;
	}

	return err;
}
