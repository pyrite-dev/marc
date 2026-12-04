#include <sys/stat.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int chmod(const char* path, mode_t mode) {
	int r = _syscall(SYS_chmod, (reg_t)path, (reg_t)mode, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
