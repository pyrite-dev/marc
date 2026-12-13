#ifndef __SYS_VM86_H__
#define __SYS_VM86_H__

#include <sys/cdefs.h>

#include <stddef.h>

struct vm86_regs {
	unsigned int eax;
	unsigned int ebx;
	unsigned int ecx;
	unsigned int edx;
	unsigned int esi;
	unsigned int edi;
	unsigned int ebp;
	unsigned int eflags;
	unsigned int ds;
	unsigned int es;
	unsigned int fs;
	unsigned int gs;
};

__BEGIN_EXTERN_C__

int vm86(int intno, struct vm86_regs* regs, void* buffer, size_t buflen);

__END_EXTERN_C__

#ifdef __KERNEL__
struct iregs;

int sys_vm86(struct iregs* iregs, int intno, struct vm86_regs* regs, void* buffer, size_t buflen);
int vm86_trap(unsigned int vector, struct iregs* iregs);
#endif

#endif
