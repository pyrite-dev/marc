#include <signal.h>
#include <errno.h>

#include <sys/syscall.h>

int sigsuspend(const sigset_t* set) {
	int r = _syscall(SYS_sigsuspend, (reg_t)set, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
