#include <errno.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

ssize_t readlink(const char* path, char* buf, size_t bufsiz) {
	int r = _syscall(SYS_readlink, (reg_t)path, (reg_t)buf, (reg_t)bufsiz, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
