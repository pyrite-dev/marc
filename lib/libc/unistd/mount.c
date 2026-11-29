#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

int mount(const char* path, const char* type, const char* source) {
	int r = _syscall(SYS_mount, (reg_t)path, (reg_t)type, (reg_t)source, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
