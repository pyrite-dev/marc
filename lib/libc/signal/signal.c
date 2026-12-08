#include <signal.h>
#include <errno.h>

#include <sys/syscall.h>

sigset_t _sigintr;

/* TODO: replace this with sigaction wrapper... */

sig_t signal(int sig, sig_t handler) {
	int err = _syscall(SYS_signal, sig, (reg_t)handler, 0, 0, 0);

	if(err < 0) {
		errno = -err;
		return SIG_ERR;
	}

	return (sig_t)err;
}
