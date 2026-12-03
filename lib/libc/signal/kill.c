#include <signal.h>
#include <errno.h>

#include <sys/syscall.h>

int kill(pid_t pid, int sig) {
	int err = _syscall(SYS_kill, pid, sig, 0, 0, 0);

	if(err < 0) {
		errno = -err;
		return -1;
	}

	return err;
}
