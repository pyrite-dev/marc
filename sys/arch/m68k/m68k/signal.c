#include <sys/proc.h>
#include <sys/errno.h>

int _signal_deliver(struct iregs* iregs, int sig, sig_t handler) {
	(void)iregs;
	(void)sig;
	(void)handler;

	return -ENOSYS;
}
