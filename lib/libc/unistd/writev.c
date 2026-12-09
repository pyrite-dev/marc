#include <errno.h>

#include <sys/types.h>
#include <sys/uio.h>
#include <sys/syscall.h>

ssize_t writev(int fd, const struct iovec* iov, int iovcnt) {
	int r = _syscall(SYS_writev, fd, (reg_t)iov, iovcnt, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
