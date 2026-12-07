#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

pid_t getpgid(pid_t pid) {
	int r = _syscall(SYS_getpgid, pid, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
