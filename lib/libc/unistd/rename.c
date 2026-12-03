#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int rename(const char* oldpath, const char* newpath) {
	int r = _syscall(SYS_rename, (reg_t)oldpath, (reg_t)newpath, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
