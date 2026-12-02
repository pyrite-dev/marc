#include <sys/proc.h>

#include <stddef.h>
#include <string.h>

extern char _exec_trampoline[];
extern char _exec_trampoline_end[];

size_t _exec_trampoline_size(void) {
	return (size_t)(_exec_trampoline_end - _exec_trampoline);
}

void _exec_start(void* stack, void* top, void* entry, int argc, char** argv) {
	unsigned int* frame;
	void*	      trampoline;

	trampoline = (char*)top - _exec_trampoline_size();
	memcpy(trampoline, _exec_trampoline, _exec_trampoline_size());

	frame = (unsigned int*)(((unsigned int)stack + 63) & ~(unsigned int)63);

	memset(frame, 0, 64);
	frame[0] = (unsigned int)frame;
	frame[1] = (unsigned int)frame + 64;
	frame[2] = (unsigned int)trampoline;

	_exec_jump(frame, entry, argc, argv);
}
