#include <sys/interrupt.h>
#include <sys/cons.h>
#include <sys/panic.h>
#include <sys/syscall.h>
#include <sys/io.h>

#include <machine/syscall.h>

#define VECTOR_IRQ_FIRST 0x20
#define VECTOR_IRQ_LAST	 0x2f

static const char* exception_names[] = {
    "divide error",
    "debug",
    "nmi",
    "breakpoint",
    "overflow",
    "bound range exceeded",
    "invalid opcode",
    "device not available",
    "double fault",
    "coprocessor segment overrun",
    "invalid tss",
    "segment not present",
    "stack fault",
    "general protection",
    "page fault",
    "reserved",
    "floating point error",
    "alignment check",
    "machine check",
    "simd floating point",
    "virtualization",
    "control protection",
    "reserved",
    "reserved",
    "reserved",
    "reserved",
    "reserved",
    "reserved",
    "hypervisor injection",
    "vmm communication",
    "security",
    "reserved",
};

void i386_trap(unsigned int vector, struct iregs* iregs) {
	const char* name;

	if(vector == I386_SYSCALL_VECTOR) {
		syscall_dispatch(iregs);
		return;
	}

	if(vector >= VECTOR_IRQ_FIRST && vector <= VECTOR_IRQ_LAST) {
		intr_dispatch(vector, iregs);

		if(vector >= VECTOR_IRQ_FIRST + 8) outb(0xa0, 0x20);
		outb(0x20, 0x20);

		return;
	}

	if(vector < sizeof(exception_names) / sizeof(exception_names[0])) {
		name = exception_names[vector];
	} else {
		name = "unexpected vector";
	}

	kprintf("\r\n%s (vector %u) at eip 0x%x, cs 0x%x, eflags 0x%x\r\n", name, vector, iregs->eip, iregs->cs, iregs->eflags);
	kprintf("eax 0x%x ebx 0x%x ecx 0x%x edx 0x%x\r\n", iregs->eax, iregs->ebx, iregs->ecx, iregs->edx);
	kprintf("esi 0x%x edi 0x%x ebp 0x%x esp 0x%x usp 0x%x\r\n", iregs->esi, iregs->edi, iregs->ebp, iregs->esp, iregs->usp);

	panic("unhandled exception");
}
