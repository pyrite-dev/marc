#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/errno.h>
#include <machine/regs.h>

extern char _signal_trampoline[];
extern char _signal_trampoline_end[];

int _signal_return(struct iregs* iregs) {
	proc_t* proc;

	(void)iregs;

	proc = proc_current();
	if(proc == NULL || proc->sig_active == 0) return -EINVAL;

	*(unsigned int*)(proc->ctx.sigsave_pfp + 8) = proc->ctx.sigsave_rip;

	proc->sig_active = 0;

	return (int)proc->ctx.sigsave_g0;
}

int _signal_deliver(struct iregs* iregs, int sig, sig_t handler) {
	proc_t*	      proc;
	unsigned int  pfp;
	unsigned int  base;
	unsigned int* frame;

	proc = proc_current();
	if(proc == NULL) return -1;

	pfp = iregs->pfp;

	__asm__ volatile("mov sp, %0" : "=r"(base));
	base = (base + 63) & ~63U;
	base += 64;

	proc->ctx.sigsave_pfp = pfp;
	proc->ctx.sigsave_rip = *(unsigned int*)(pfp + 8);
	proc->ctx.sigsave_g0  = iregs->g0;

	frame	 = (unsigned int*)base;
	frame[0] = iregs->g0;
	frame[1] = proc->ctx.sigsave_rip;
	frame[2] = (unsigned int)handler;
	frame[3] = (unsigned int)sig;

	{
		char*	      dst = (char*)base + 16;
		const char*   src = _signal_trampoline;
		unsigned int  n   = (unsigned int)(_signal_trampoline_end - _signal_trampoline);

		/* copy inline, so it does not destroy frame... */
		while(n-- > 0) *dst++ = *src++;
	}

	*(unsigned int*)(pfp + 8) = base + 16;

	proc->sig_active = sig;

	return 0;
}
