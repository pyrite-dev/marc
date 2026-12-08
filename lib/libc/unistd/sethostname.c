#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

int sethostname(const char* name, size_t len) {
	int r;

	if(name == NULL || len == 0) {
		errno = EINVAL;
		return -1;
	}

	r = _syscall(SYS_sethostname, (reg_t)name, (reg_t)len, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
