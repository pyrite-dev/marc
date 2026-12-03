#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int chdir(const char* path) {
	int r = _syscall(SYS_chdir, (reg_t)path, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
