#include <signal.h>
#include <errno.h>

#include <sys/syscall.h>

int sigprocmask(int how, const sigset_t* set, sigset_t* oset) {
	int r = _syscall(SYS_sigprocmask, how, (reg_t)set, (reg_t)oset, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
