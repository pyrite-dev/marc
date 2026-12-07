#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/errno.h>

#include <machine/regs.h>

extern char _signal_trampoline[];

int _signal_deliver(struct iregs* iregs, int sig, sig_t handler) {
	proc_t*	      proc;
	unsigned int  base;
	struct iregs* saved;

	proc = proc_current();
	if(proc == NULL) return -1;

	base   = (iregs->usp - (sizeof(struct iregs) + 16)) & ~7U;
	saved  = (struct iregs*)base;
	*saved = *iregs;

	proc->ctx.sigsave_pfp = base;
	proc->sig_active      = sig;

	iregs->usp  = base;
	iregs->pc   = (unsigned int)_signal_trampoline;
	iregs->a[0] = (unsigned int)handler;
	iregs->d[0] = (unsigned int)sig;

	return 0;
}

int _signal_return(struct iregs* iregs) {
	proc_t*	      proc;
	struct iregs* saved;

	proc = proc_current();
	if(proc == NULL || proc->sig_active == 0) return -EINVAL;

	saved = (struct iregs*)proc->ctx.sigsave_pfp;
	if(saved == NULL) return -EINVAL;

	*iregs = *saved;

	proc->sig_active = 0;

	return (int)iregs->d[0];
}
