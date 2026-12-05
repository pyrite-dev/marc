#include <sys/proc.h>
#include <sys/errno.h>

int _signal_deliver(struct iregs* iregs, int sig, sig_t handler) {
	return -ENOSYS;
}

int _signal_return(struct iregs* iregs) {
	proc_t*	      proc;
	struct iregs* saved;

	proc = proc_current();
	if(proc == NULL || proc->sig_active == 0) return -EINVAL;

	saved = (struct iregs*)proc->sigsave_pfp;
	if(saved == NULL) return -EINVAL;

	*iregs = *saved;

	proc->sig_active = 0;

	return (int)iregs->d[0];
}
