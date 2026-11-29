#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

int umount(const char* path) {
	int r = _syscall(SYS_umount, (reg_t)path, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
