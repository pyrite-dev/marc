#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

int setlogin(const char* name) {
	int r = _syscall(SYS_setlogin, (reg_t)name, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
