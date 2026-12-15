#include <errno.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

int link(const char* oldpath, const char* newpath) {
	int r = _syscall(SYS_link, (reg_t)oldpath, (reg_t)newpath, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
