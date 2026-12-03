#include <sys/stat.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int stat(const char* path, struct stat* buf) {
	int r = _syscall(SYS_stat, (reg_t)path, (reg_t)buf, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
