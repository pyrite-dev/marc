#include <fcntl.h>
#include <errno.h>
#include <stdarg.h>

#include <sys/syscall.h>
#include <sys/types.h>

int open(const char* pathname, int flags, ...) {
	mode_t mode = 0;
	int    fd;

	if(flags & O_CREAT) {
		va_list ap;

		va_start(ap, flags);
		mode = va_arg(ap, mode_t);
		va_end(ap);
	}

	fd = _syscall(SYS_open, (reg_t)pathname, flags, (reg_t)mode, 0, 0);

	if(fd < 0) {
		errno = -fd;
		return -1;
	}

	return fd;
}
