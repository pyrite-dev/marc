#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/errno.h>
#include <sys/uaccess.h>

#include <machine/regs.h>

extern char _signal_trampoline[];
extern char _signal_trampoline_end[];

int _signal_deliver(struct iregs* iregs, int sig, sig_t handler) {
	proc_t*	      proc;
	unsigned int  base;
	unsigned int  tramp;
	size_t	      tramp_size;
	struct iregs* saved;

	proc = proc_current();
	if(proc == NULL) return -1;

	tramp_size = (size_t)(_signal_trampoline_end - _signal_trampoline);

	base  = (iregs->usp - (sizeof(struct iregs) + tramp_size + 16)) & ~15U;
	saved = (struct iregs*)base;
	tramp = (base + sizeof(*saved) + 3) & ~3U;

	if(copyout(saved, iregs, sizeof(*saved)) != 0) return -1;
	if(copyout((void*)tramp, _signal_trampoline, tramp_size) != 0) return -1;

	proc->ctx.sigsave_pfp = base;
	proc->sig_active      = sig;

	iregs->usp = base;
	iregs->eip = tramp;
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

	if(copyin(iregs, saved, sizeof(*iregs)) != 0) return -EFAULT;

	iregs->cs     = I386_SEG_UCODE;
	iregs->ss     = I386_SEG_UDATA;
	iregs->ds     = I386_SEG_UDATA;
	iregs->es     = I386_SEG_UDATA;
	iregs->fs     = I386_SEG_UDATA;
	iregs->gs     = 0x33; /* TLS selector */
	iregs->eflags = (iregs->eflags & ~0x00027400U) | 0x200U;

	proc->sig_active = 0;

	return (int)iregs->eax;
}
