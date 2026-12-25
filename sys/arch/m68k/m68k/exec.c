#include <sys/exec.h>
#include <sys/sched.h>
#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/errno.h>

#include <stddef.h>
#include <string.h>

const int _exec_elf_machine = 4; /* EM_68K */

#define R_68K_NONE 0
#define R_68K_32   1
#define R_68K_16   2
#define R_68K_8	   3
#define R_68K_PC32 4
#define R_68K_PC16 5
#define R_68K_PC8  6

int _exec_elf_reloc(unsigned int type, unsigned int* loc, paddr_t bias, paddr_t P, paddr_t S, paddr_t addend, int rela) {
	switch(type) {
	case R_68K_NONE:
		return 0;
	case R_68K_32:
		if(rela)
			*loc = (unsigned int)(S + addend);
		else
			*loc += bias;
		return 0;
	case R_68K_16:
		if(rela)
			*(unsigned short*)loc = (unsigned short)(S + addend);
		else
			*(unsigned short*)loc += bias;
		return 0;
	case R_68K_8:
		if(rela)
			*(unsigned char*)loc = (unsigned char)(S + addend);
		else
			*(unsigned char*)loc += bias;
		return 0;
	case R_68K_PC32:
		if(rela)
			*loc = (unsigned int)(S + addend - P);
		return 0;
	case R_68K_PC16:
		if(rela)
			*(unsigned short*)loc = (unsigned short)(S + addend - P);
		return 0;
	case R_68K_PC8:
		if(rela)
			*(unsigned char*)loc = (unsigned char)(S + addend - P);
		return 0;
	default:
		return -ENOEXEC;
	}
}

extern char _exec_trampoline[];
extern char _exec_trampoline_end[];
extern void _exec_jump_stack(void* frame, void* entry, int argc, char** argv, void* stack_top);

size_t _exec_trampoline_size(void) {
	return (size_t)(_exec_trampoline_end - _exec_trampoline);
}

void _exec_start(void* stack, void* top, void* entry, int argc, char** argv, char** envp, void* frame_anchor, void* auxv) {
	unsigned int* frame;
	void*	      trampoline;
	thread_t*     thread;
	unsigned int  stack_top;

	trampoline = (char*)top - _exec_trampoline_size();
	memcpy(trampoline, _exec_trampoline, _exec_trampoline_size());

	frame = (unsigned int*)((unsigned int)frame_anchor & ~7U);

	frame -= 5;
	frame[0] = (unsigned int)trampoline;
	frame[1] = (unsigned int)argc;
	frame[2] = (unsigned int)argv;
	frame[3] = (unsigned int)envp;
	frame[4] = (unsigned int)auxv;

	thread    = thread_current();
	stack_top = ((unsigned int)thread->kstack_base + thread->kstack_size) & ~3U;

	sched_preempt_enable();

	_exec_jump_stack(frame, entry, argc, argv, (void*)stack_top);
}
