#include <sys/exec.h>
#include <sys/sched.h>
#include <sys/proc.h>
#include <sys/errno.h>

#include <machine/pmap.h>

#include <stddef.h>
#include <string.h>

const int _exec_elf_machine = 3; /* EM_386 */

#define R_386_NONE  0
#define R_386_32    1
#define R_386_PC32  2
#define R_386_PLT32 4
#define R_386_16    20
#define R_386_PC16  21
#define R_386_8     22
#define R_386_PC8   23

int _exec_elf_reloc(unsigned int type, unsigned int* loc, paddr_t bias, paddr_t P, paddr_t S, paddr_t addend, int rela) {
	(void)bias;

	switch(type) {
	case R_386_NONE:
		return 0;
	case R_386_32:
		if(rela)
			*loc = (unsigned int)(S + addend);
		else
			*loc = (unsigned int)(S + *loc);
		return 0;
	case R_386_16:
		if(rela)
			*(unsigned short*)loc = (unsigned short)(S + addend);
		else
			*(unsigned short*)loc = (unsigned short)(S + *(unsigned short*)loc);
		return 0;
	case R_386_8:
		if(rela)
			*(unsigned char*)loc = (unsigned char)(S + addend);
		else
			*(unsigned char*)loc = (unsigned char)(S + *(unsigned char*)loc);
		return 0;
	case R_386_PC32:
	case R_386_PLT32:
		if(rela)
			*loc = (unsigned int)(S + addend - P);
		else
			*loc = (unsigned int)(S + *loc - P);
		return 0;
	case R_386_PC16:
		if(rela)
			*(unsigned short*)loc = (unsigned short)(S + addend - P);
		else
			*(unsigned short*)loc = (unsigned short)(S + *(unsigned short*)loc - P);
		return 0;
	case R_386_PC8:
		if(rela)
			*(unsigned char*)loc = (unsigned char)(S + addend - P);
		else
			*(unsigned char*)loc = (unsigned char)(S + *(unsigned char*)loc - P);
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

void _exec_start(void* stack, void* top, void* entry, int argc, char** argv, char** envp) {
	unsigned int* frame;
	void*	      trampoline;

	(void)stack;

	trampoline = (char*)top - _exec_trampoline_size();
	memcpy(trampoline, _exec_trampoline, _exec_trampoline_size());

	frame = (unsigned int*)((unsigned int)envp & ~15U);

	frame -= 4;
	frame[0] = (unsigned int)trampoline;
	frame[1] = (unsigned int)argc;
	frame[2] = (unsigned int)argv;
	frame[3] = (unsigned int)envp;

	sched_preempt_enable();

	pmap_activate(pmap_kernel());

	_exec_jump(frame, entry, argc, argv);
}
