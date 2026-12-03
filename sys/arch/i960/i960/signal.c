#include <sys/proc.h>
#include <sys/thread.h>
#include <machine/regs.h>

#include <string.h>

extern char _signal_trampoline[];
extern char _signal_trampoline_end[];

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

	proc->sigsave_pfp = pfp;
	proc->sigsave_rip = *(unsigned int*)(pfp + 8);
	proc->sigsave_g0  = iregs->g0;

	frame	 = (unsigned int*)base;
	frame[0] = iregs->g0;
	frame[1] = proc->sigsave_rip;
	frame[2] = (unsigned int)handler;
	frame[3] = (unsigned int)sig;

	memcpy((char*)base + 16, _signal_trampoline,
	       (size_t)(_signal_trampoline_end - _signal_trampoline));

	*(unsigned int*)(pfp + 8) = base + 16;

	proc->sig_active = sig;

	return 0;
}
