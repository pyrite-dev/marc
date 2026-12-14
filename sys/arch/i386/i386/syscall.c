#include <sys/syscall.h>

void _syscall_args(struct iregs* iregs, struct syscall_args* args) {
	args->number = iregs->eax;
	args->arg1   = iregs->ebx;
	args->arg2   = iregs->ecx;
	args->arg3   = iregs->edx;
	args->arg4   = iregs->esi;
	args->arg5   = iregs->edi;
	args->arg6   = iregs->ebp;
}

void _syscall_return(struct iregs* iregs, reg_t v) {
	iregs->eax = v;
}
