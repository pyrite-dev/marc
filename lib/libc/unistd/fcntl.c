#include <fcntl.h>
#include <errno.h>
#include <stdarg.h>

#include <sys/syscall.h>

int fcntl(int fd, int cmd, ...) {
	int arg = 0;
	int err;

	if(cmd == F_DUPFD || cmd == F_SETFD || cmd == F_SETFL ||
	   cmd == F_GETLK || cmd == F_SETLK || cmd == F_SETLKW) {
		va_list ap;

		va_start(ap, cmd);
		arg = va_arg(ap, int);
		va_end(ap);
	}

	err = _syscall(SYS_fcntl, fd, cmd, arg, 0, 0);

	if(err < 0) {
		errno = -err;
		return -1;
	}

	return err;
}
