#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

gid_t getegid(void) {
	int r = _syscall(SYS_getegid, 0, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
