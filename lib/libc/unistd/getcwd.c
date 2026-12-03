#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

char* getcwd(char* buf, size_t size) {
	int r = _syscall(SYS_getcwd, (reg_t)buf, (reg_t)size, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return NULL;
	}

	return buf;
}
