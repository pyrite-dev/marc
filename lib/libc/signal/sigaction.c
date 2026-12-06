#include <signal.h>
#include <errno.h>

#include <sys/syscall.h>

int sigaction(int sig, const struct sigaction* act, struct sigaction* oact) {
	int r = _syscall(SYS_sigaction, sig, (reg_t)act, (reg_t)oact, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return 0;
}
