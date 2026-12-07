#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/errno.h>
#include <sys/uaccess.h>

#include <machine/regs.h>

extern char _signal_trampoline[];

int _signal_deliver(struct iregs* iregs, int sig, sig_t handler) {
	proc_t*	      proc;
	unsigned int  base;
	struct iregs* saved;

	proc = proc_current();
	if(proc == NULL) return -1;

	base  = (iregs->usp - (sizeof(struct iregs) + 16)) & ~15U;
	saved = (struct iregs*)base;
	copyout(saved, iregs, sizeof(*saved));

	proc->ctx.sigsave_pfp = base;
	proc->sig_active      = sig;

	iregs->usp = base;
	iregs->eip = (unsigned int)_signal_trampoline;
	iregs->eax = (unsigned int)handler;
	iregs->ecx = (unsigned int)sig;

	return 0;
}

int _signal_return(struct iregs* iregs) {
	proc_t*	      proc;
	struct iregs* saved;

	proc = proc_current();
	if(proc == NULL || proc->sig_active == 0) return -EINVAL;

	saved = (struct iregs*)proc->ctx.sigsave_pfp;
	if(saved == NULL) return -EINVAL;

	copyin(iregs, saved, sizeof(*iregs));

	proc->sig_active = 0;

	return (int)iregs->eax;
}
