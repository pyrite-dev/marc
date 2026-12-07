#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int setpgid(pid_t pid, pid_t pgid) {
	int r = _syscall(SYS_setpgid, pid, pgid, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
