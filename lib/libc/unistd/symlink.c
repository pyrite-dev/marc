#include <errno.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

int symlink(const char* target, const char* link) {
	int r = _syscall(SYS_symlink, (reg_t)target, (reg_t)link, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
