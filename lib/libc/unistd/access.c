#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int access(const char* path, int mode) {
	int r = _syscall(SYS_access, (reg_t)path, (reg_t)mode, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
