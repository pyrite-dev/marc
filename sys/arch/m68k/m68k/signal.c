#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/errno.h>
#include <sys/uaccess.h>

#include <machine/regs.h>

extern char _signal_trampoline[];
extern char _signal_trampoline_end[];

int _signal_deliver(struct iregs* iregs, int sig, sig_t handler) {
	proc_t*	     proc;
	unsigned int base;
	unsigned int tramp;
	size_t	     tramp_size;

	proc = proc_current();
	if(proc == NULL) return -1;

	/* the trampoline must live in user memory, not kernel text */
	tramp_size = (size_t)(_signal_trampoline_end - _signal_trampoline);
	base	   = (iregs->usp - (sizeof(struct iregs) + tramp_size + 16)) & ~7U;
	tramp	   = (base + sizeof(struct iregs) + 3) & ~3U;

	if(copyout((void*)base, iregs, sizeof(*iregs)) != 0) return -1;
	if(copyout((void*)tramp, _signal_trampoline, tramp_size) != 0) return -1;

	proc->ctx.sigsave_pfp = base;
	proc->sig_active      = sig;

	iregs->usp  = base;
	iregs->pc   = tramp;
	iregs->a[0] = (unsigned int)handler;
	iregs->d[0] = (unsigned int)sig;

	return 0;
}

int _signal_return(struct iregs* iregs) {
	proc_t*	      proc;
	thread_t*     thread;
	struct iregs  saved;
	unsigned int* frame;

	proc = proc_current();
	if(proc == NULL || proc->sig_active == 0) return -EINVAL;

	frame = (unsigned int*)proc->ctx.sigsave_pfp;
	if(frame == NULL) return -EINVAL;
	if(copyin(&saved, frame, sizeof(saved)) != 0) return -EFAULT;

	*iregs = saved;

	/* the saved frame is user-writable: keep user mode and our kstack */
	iregs->sr &= 0x1fU;
	thread = thread_current();
	if(thread != NULL && thread->kstack_base != NULL)
		iregs->sp = ((unsigned int)thread->kstack_base + thread->kstack_size) & ~3U;

	proc->sig_active = 0;

	return (int)iregs->d[0];
}
