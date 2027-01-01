#include <sys/interrupt.h>
#include <sys/cons.h>
#include <sys/panic.h>
#include <sys/syscall.h>
#include <sys/io.h>
#include <sys/proc.h>
#include <sys/uaccess.h>
#include <sys/vm86.h>
#include <sys/vm.h>

#include <machine/syscall.h>
#include <machine/pmap.h>
#include <sys/thread.h>
#include <sys/sched.h>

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

static unsigned int i386_get_cr3(void) {
	unsigned int value;

	__asm__ __volatile__("mov %%cr3, %0" : "=r"(value));

	return value;
}

extern char _int_stack[];

static void trap_stack_dump(struct iregs* iregs) {
	thread_t*    thread = thread_current();
	unsigned int sp	    = iregs->esp;
	unsigned int lo	    = 0;
	unsigned int hi	    = 0;

	if((sp & 3) != 0) return;
	if(thread != NULL && thread->kstack_base != NULL) {
		lo = (unsigned int)thread->kstack_base;
		hi = lo + (unsigned int)thread->kstack_size;
	}
	if(sp < lo || sp + 32 > hi) {
		lo = (unsigned int)_int_stack;
		hi = lo + 16384;
	}
	if(sp < lo || sp + 32 > hi) return;
	kprintf("stack %x %x %x %x %x %x %x %x\r\n", ((unsigned int*)sp)[0], ((unsigned int*)sp)[1],
		((unsigned int*)sp)[2], ((unsigned int*)sp)[3], ((unsigned int*)sp)[4], ((unsigned int*)sp)[5],
		((unsigned int*)sp)[6], ((unsigned int*)sp)[7]);
}

static unsigned int i386_get_cr2(void) {
	unsigned int value;

	__asm__ __volatile__("mov %%cr2, %0" : "=r"(value));

	return value;
}

void i386_intr_signal_deliver(struct iregs* iregs) {
	if((iregs->cs & 3) != 3 || (iregs->eflags & 0x20000)) return;

	__asm__ __volatile__("sti" ::: "memory");

	signal_deliver(iregs);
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

		if(sched_started && (iregs->cs & 3) == 3) {
			sched_preempt((thread_context_t*)iregs);
			i386_intr_signal_deliver(iregs);
		}

		return;
	}

	if(vm86_trap(vector, iregs)) return;

	if(vector == 14) {
		unsigned int address = i386_get_cr2();

		/* A fault during copyin/copyout is recoverable. */
		if(vm_fault(proc_current(), address, (iregs->oesp & 2) != 0) == 0) return;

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

		kprintf("\r\npage fault at 0x%x, eip 0x%x, cs 0x%x, eflags 0x%x, err 0x%x\r\n", address, iregs->eip, iregs->cs, iregs->eflags, iregs->oesp);
		kprintf("eax 0x%x ebx 0x%x ecx 0x%x edx 0x%x\r\n", iregs->eax, iregs->ebx, iregs->ecx, iregs->edx);
		kprintf("esi 0x%x edi 0x%x ebp 0x%x esp 0x%x usp 0x%x\r\n", iregs->esi, iregs->edi, iregs->ebp, iregs->esp, iregs->usp);
		kprintf("ss 0x%x ds 0x%x es 0x%x fs 0x%x gs 0x%x\r\n", iregs->ss, iregs->ds, iregs->es, iregs->fs, iregs->gs);
		{
			proc_t*	  proc	 = proc_current();
			thread_t* thread = thread_current();
			pmap_t	  pmap	 = pmap_current();

			kprintf("cr3 0x%x active_pmap 0x%x pd 0x%x kernel_pmap 0x%x\r\n", i386_get_cr3(), (unsigned int)pmap, pmap != NULL ? (unsigned int)pmap->pd : 0, (unsigned int)pmap_kernel());
			kprintf("proc 0x%x pid %d proc_pmap 0x%x thread 0x%x uaccess_active %d\r\n", (unsigned int)proc, proc != NULL ? (int)proc->pid : -1, proc != NULL ? (unsigned int)proc->pmap : 0, (unsigned int)thread, thread != NULL ? thread->uaccess_active : -1);
			kprintf("cmd %s err 0x%x\r\n", proc != NULL ? proc->cmdname : "-", iregs->oesp);
			trap_stack_dump(iregs);
			{
				unsigned int pdi  = address >> 22;
				unsigned int pti  = (address >> 12) & 1023;
				unsigned int pde  = pmap != NULL && pmap->pd != NULL ? pmap->pd[pdi] : 0;
				unsigned int kpde = pmap_kernel()->pd[pdi];
				unsigned int pte  = (pde & 1) ? ((unsigned int*)(pde & ~0xfffU))[pti] : 0;
				unsigned int kpte = (kpde & 1) ? ((unsigned int*)(kpde & ~0xfffU))[pti] : 0;

				kprintf("pde 0x%x pte 0x%x kernel_pde 0x%x kernel_pte 0x%x\r\n", pde, pte, kpde, kpte);
			}
		}
		panic("page fault");
	}

	if(vector == 7 && (iregs->cs & 3) == 3) {
		proc_t* proc = proc_current();

		if(proc != NULL) {
			__asm__ __volatile__("sti" ::: "memory");
			proc_post_signal(proc, SIGFPE);
			signal_deliver(iregs);
			return;
		}
	}

	if((vector == 6 || vector == 13) && (iregs->cs & 3) == 3) {
		proc_t* proc = proc_current();

		if(proc != NULL) {
			__asm__ __volatile__("sti" ::: "memory");
			proc_post_signal(proc, vector == 6 ? SIGILL : SIGSEGV);
			signal_deliver(iregs);
			return;
		}
	}

	if(vector < sizeof(exception_names) / sizeof(exception_names[0])) {
		name = exception_names[vector];
	} else {
		name = "unexpected vector";
	}

	kprintf("\r\n%s (vector %u) at eip 0x%x, cs 0x%x, eflags 0x%x, err 0x%x\r\n", name, vector, iregs->eip, iregs->cs, iregs->eflags, iregs->oesp);
	{
		proc_t*	  proc	 = proc_current();
		thread_t* thread = thread_current();
		kprintf("proc 0x%x pid %d cmd %s thread 0x%x ktop 0x%x\r\n", (unsigned int)proc, proc != NULL ? (int)proc->pid : -1, proc != NULL ? proc->cmdname : "-", (unsigned int)thread, iregs->ktop);
		trap_stack_dump(iregs);
	}
	kprintf("eax 0x%x ebx 0x%x ecx 0x%x edx 0x%x\r\n", iregs->eax, iregs->ebx, iregs->ecx, iregs->edx);
	kprintf("esi 0x%x edi 0x%x ebp 0x%x esp 0x%x usp 0x%x\r\n", iregs->esi, iregs->edi, iregs->ebp, iregs->esp, iregs->usp);

	panic("unhandled exception");
}
