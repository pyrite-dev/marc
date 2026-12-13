#include <sys/interrupt.h>
#include <sys/cons.h>
#include <sys/panic.h>
#include <sys/syscall.h>
#include <sys/io.h>
#include <sys/proc.h>
#include <sys/uaccess.h>
#include <sys/vm86.h>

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

static unsigned int i386_get_cr2(void) {
	unsigned int value;

	__asm__ __volatile__("mov %%cr2, %0" : "=r"(value));

	return value;
}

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

	if(vm86_trap(vector, iregs)) return;

	if(vector == 14) {
		unsigned int address = i386_get_cr2();

		/* A fault during copyin/copyout is recoverable. */
		if(uaccess_fault()) return;

		if((iregs->cs & 3) == 3) {
			proc_t* proc = proc_current();

			if(proc != NULL) {
				/* The trap gate cleared IF; signal delivery may sleep. */
				__asm__ __volatile__("sti" ::: "memory");

				proc_post_signal(proc, SIGSEGV);
				signal_deliver(iregs);
				return;
			}
		}

		kprintf("\r\npage fault at 0x%x, eip 0x%x, cs 0x%x, eflags 0x%x\r\n", address, iregs->eip, iregs->cs, iregs->eflags);
		panic("page fault");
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
