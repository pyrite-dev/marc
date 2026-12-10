#include <sys/exec.h>
#include <sys/sched.h>
#include <sys/proc.h>
#include <sys/errno.h>

#include <stddef.h>
#include <string.h>

const int _exec_elf_machine = 19; /* EM_960 */

#define ELF_R_960_NONE	    0
#define ELF_R_960_12	    1
#define ELF_R_960_32	    2
#define ELF_R_960_IP24	    3
#define ELF_R_960_SUB	    4
#define ELF_R_960_OPTCALL   5
#define ELF_R_960_OPTCALLX  6
#define ELF_R_960_OPTCALLXA 7

int _exec_elf_reloc(unsigned int type, unsigned int* loc, paddr_t bias, paddr_t P, paddr_t S, paddr_t addend, int rela) {
	switch(type) {
	case ELF_R_960_NONE:
	case ELF_R_960_12:
	case ELF_R_960_OPTCALL:
		return 0;
	case ELF_R_960_IP24:
		*loc = (*loc & 0xff000000) | ((S - P) & 0xffffff);
		return 0;
	case ELF_R_960_32:
		*loc = S + (rela ? addend : *loc);
		return 0;
	default:
		return -ENOEXEC;
	}
}

extern char _exec_trampoline[];
extern char _exec_trampoline_end[];

size_t _exec_trampoline_size(void) {
	return (size_t)(_exec_trampoline_end - _exec_trampoline);
}

void _exec_start(void* stack, void* top, void* entry, int argc, char** argv, char** envp, void* frame_anchor, void* auxv) {
	unsigned int* frame;
	void*	      trampoline;

	(void)frame_anchor;
	(void)auxv;

	trampoline = (char*)top - _exec_trampoline_size();
	memcpy(trampoline, _exec_trampoline, _exec_trampoline_size());

	frame = (unsigned int*)(((unsigned int)stack + 63) & ~(unsigned int)63);

	memset(frame, 0, 64);
	frame[0] = (unsigned int)frame;
	frame[1] = (unsigned int)frame + 64;
	frame[2] = (unsigned int)trampoline;
	frame[3] = (unsigned int)envp;

	sched_preempt_enable();

	_exec_jump(frame, entry, argc, argv);
}
