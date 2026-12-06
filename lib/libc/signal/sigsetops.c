#include <signal.h>
#include <errno.h>

int sigemptyset(sigset_t* set) {
	*set = 0;
	return 0;
}

int sigfillset(sigset_t* set) {
	*set = (sigset_t)~0U;
	return 0;
}

int sigaddset(sigset_t* set, int sig) {
	if(sig <= 0 || sig >= NSIG) {
		errno = EINVAL;
		return -1;
	}

	*set |= (1U << sig);
	return 0;
}

int sigdelset(sigset_t* set, int sig) {
	if(sig <= 0 || sig >= NSIG) {
		errno = EINVAL;
		return -1;
	}

	*set &= ~(1U << sig);
	return 0;
}

int sigismember(const sigset_t* set, int sig) {
	if(sig <= 0 || sig >= NSIG) {
		errno = EINVAL;
		return -1;
	}

	return (*set & (1U << sig)) != 0;
}
