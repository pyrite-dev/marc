#include <sys/interrupt.h>
#include <sys/cons.h>
#include <sys/panic.h>
#include <sys/sched.h>
#include <sys/syscall.h>
#include <sys/proc.h>
#include <sys/thread.h>
#include <sys/uaccess.h>
#include <sys/vm.h>

#include <machine/cpu.h>

#define VECTOR_BUS_ERROR     2
#define VECTOR_ADDRESS_ERROR 3
#define VECTOR_SPURIOUS	     24
#define VECTOR_AUTOVECTOR_1  25
#define VECTOR_AUTOVECTOR_7  31
#define VECTOR_TRAP_0	     32
#define VECTOR_TRAP_1	     33
#define VECTOR_TRAP_15	     47

/* number of autovector interrupts currently on the kernel stack */
static volatile unsigned int intr_depth;

extern volatile unsigned int m68k_probe_recover_pc;
extern volatile int	     m68k_probe_faulted;

static int m68k_user_fault(struct iregs* frame, int sig) {
	proc_t*	  proc;
	thread_t* thread;

	if((frame->sr & 0x2000) != 0) return 0;

	proc = proc_current();
	if(proc == NULL) return 0;

	thread = thread_current();
	if(thread != NULL && thread->kstack_base != NULL)
		frame->sp = ((unsigned int)thread->kstack_base + thread->kstack_size - 4) & ~3U;

	/* Allow interrupts while delivering the signal. */
	__asm__ __volatile__("movew #0x2000,%%sr" ::: "cc");

	proc_post_signal(proc, sig);
	{
		unsigned int pc = frame->pc;

		signal_deliver(frame);

		/* Blocked or ignored: do not return to the faulting instruction. */
		if(frame->pc == pc) {
			proc->sigdeath = sig;
			proc_exit(0);
		}
	}

	return 1;
}

static const char* exception_names[] = {
    "reset stack pointer",
    "reset program counter",
    "bus error",
    "address error",
    "illegal instruction",
    "zero divide",
    "CHK instruction",
    "TRAPV instruction",
    "privilege violation",
    "trace",
    "line 1010 emulator",
    "line 1111 emulator",
    "reserved",
    "reserved",
    "reserved",
    "uninitialized interrupt",
};

void m68k_trap(unsigned int vector, struct iregs* frame) {
	unsigned char* ef = (unsigned char*)frame + sizeof(struct iregs);
	unsigned short sr;
	unsigned int   pc;
	unsigned int   address;
	const char*    name;
	int	       i;

	if(vector == VECTOR_SPURIOUS) return;

	if(vector == VECTOR_TRAP_0) {
		__asm__ __volatile__("movew #0x2000,%%sr" ::: "cc");
		syscall_dispatch(frame);
		return;
	}

	if(vector == VECTOR_TRAP_1) {
		if(sched_started) sched_preempt((thread_context_t*)frame);
		return;
	}

	if(vector >= VECTOR_AUTOVECTOR_1 && vector <= VECTOR_AUTOVECTOR_7) {
		intr_depth++;
		intr_dispatch(vector, frame);
		intr_depth--;

		if(intr_depth == 0 && sched_started) sched_preempt((thread_context_t*)frame);

		return;
	}

	if(vector < sizeof(exception_names) / sizeof(exception_names[0])) {
		name = exception_names[vector];
	} else if(vector >= VECTOR_TRAP_0 && vector <= VECTOR_TRAP_15) {
		name = "TRAP instruction";
	} else {
		name = "unexpected vector";
	}

	if(vector == VECTOR_BUS_ERROR || vector == VECTOR_ADDRESS_ERROR) {
		int write	      = 1;
		int translation_fault = 1;

		if(m68k_cpu >= M68K_CPU_68020) {
			unsigned short format = *(volatile unsigned short*)(ef + 6) & 0xf000;

			sr = *(volatile unsigned short*)ef;
			pc = *(volatile unsigned int*)(ef + 2);

			if(m68k_cpu == M68K_CPU_68040) {
				translation_fault = 0;
			}

			if(m68k_cpu == M68K_CPU_68040 && format == 0x7000) {
				unsigned short ssw = *(volatile unsigned short*)(ef + 12);

				address		  = *(volatile unsigned int*)(ef + 20);
				write		  = (ssw & 0x0300) != 0x0100;
				translation_fault = (ssw & 0x0400) != 0;
				frame->sp	  = (unsigned int)ef + 60;
			} else {
				unsigned short ssw = *(volatile unsigned short*)(ef + 10);

				address = *(volatile unsigned int*)(ef + 16);
				write	= (ssw & 0x0040) == 0;

				/* group 0 frames are larger than the normal 8-byte frame */
				if(format == 0xa000)
					frame->sp = (unsigned int)ef + 32;
				else if(format == 0xb000)
					frame->sp = (unsigned int)ef + 92;
			}
		} else {
			/* group 0 frame: special status word, access address, instruction register, SR, PC */
			address	  = *(volatile unsigned int*)(ef + 2);
			sr	  = *(volatile unsigned short*)(ef + 8);
			pc	  = *(volatile unsigned int*)(ef + 10);
			frame->sp = (unsigned int)ef + 14;
		}

		if(vector == VECTOR_BUS_ERROR && translation_fault &&
		   vm_fault(proc_current(), address, write) == 0)
			return;

		/* A fault during copyin/copyout is recoverable. */
		if(uaccess_fault()) return;

		kprintf("\r\n%s user fault pid %d %s pc 0x%x addr 0x%x write %d trans %d a6 0x%x\r\n", name, proc_current() ? proc_current()->pid : -1, proc_current() ? proc_current()->cmdname : "?", pc, address, write, translation_fault, frame->a[6]);
		if(m68k_user_fault(frame, SIGSEGV)) return;

		kprintf("\r\n%s at pc 0x%x, accessing 0x%x\r\n", name, pc, address);
	} else {
		sr = *(volatile unsigned short*)ef;
		pc = *(volatile unsigned int*)(ef + 2);

		/* The PMMU probe expects an F-line exception when no 68851 exists. */
		if(vector == 11 && m68k_probe_recover_pc != 0) {
			m68k_probe_faulted = 1;
			frame->pc	   = m68k_probe_recover_pc;
			return;
		}

		if(vector == 4 || vector == 8 || vector == 10 || vector == 11 || vector == 5 || vector == 6 || vector == 7)
			kprintf("\r\n%s user fault vector %d pc 0x%x\r\n", name, vector, pc);
		if((vector == 4 || vector == 8 || vector == 10 || vector == 11) && m68k_user_fault(frame, SIGILL)) return;
		if((vector == 5 || vector == 6 || vector == 7) && m68k_user_fault(frame, SIGFPE)) return;

		kprintf("\r\n%s (vector %d) at pc 0x%x\r\n", name, vector, pc);
	}

	kprintf("sr 0x%x", sr);
	for(i = 0; i < 8; i++) kprintf(" d%d 0x%x", i, frame->d[i]);
	kprintf("\r\n");
	for(i = 0; i < 7; i++) kprintf(" a%d 0x%x", i, frame->a[i]);
	kprintf("\r\n");

	panic("unhandled exception");
}
