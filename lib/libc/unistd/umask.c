#include <sys/stat.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

mode_t umask(mode_t mask) {
	int err = _syscall(SYS_umask, (reg_t)mask, 0, 0, 0, 0);

	if(err < 0) {
		errno = -err;
		return (mode_t)-1;
	}

	return (mode_t)err;
}
