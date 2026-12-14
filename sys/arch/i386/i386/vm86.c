#include <sys/vm86.h>
#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/uaccess.h>
#include <sys/sched.h>

#include <machine/interrupt.h>
#include <machine/pmap.h>
#include <machine/regs.h>

#include <stddef.h>
#include <string.h>

/*
 * Low memory layout used by VM86:
 *
 *   0x60000  kernel entry stub (sets the segment registers and jumps)
 *   0x100000 end of the user-accessible real-mode address space
 *
 * User code and data live wherever the user puts them below 1MB.
 */
#define VM86_STUB_SEG  0x6000
#define VM86_STUB_PHYS (VM86_STUB_SEG << 4)
#define VM86_LOW_TOP   0x100000

#define VM86_EFLAGS	 0x00023202U /* VM | IOPL 3 | IF | reserved */
#define VM86_EFLAGS_MASK 0x00000cd5U /* arithmetic flags, DF and OF */

struct vm86_context {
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
	unsigned int eip;
	unsigned int cs;
	unsigned int esp;
	unsigned int ss;
};

static struct vm86_context vm86_ctx;
static struct iregs	   vm86_saved_iregs;

static struct vm86_struct* vm86_user;

static unsigned int vm86_seg_ds;
static unsigned int vm86_seg_es;
static unsigned int vm86_seg_fs;
static unsigned int vm86_seg_gs;

static volatile int vm86_active;

void _vm86_enter(struct vm86_context* ctx);

static unsigned char* vm86_emit_seg(unsigned char* p, unsigned char op, unsigned int value) {
	*p++ = 0xb8; /* mov ax, imm16 */
	*p++ = value & 0xff;
	*p++ = (value >> 8) & 0xff;
	*p++ = 0x8e; /* mov sreg, ax */
	*p++ = op;

	return p;
}

static void vm86_finish(struct iregs* iregs, int retval) {
	struct vm86_regs out;
	int		 error;

	/* Leave VM86 mode before touching user memory. */
	vm86_active = 0;

	i386_vm86_iomap(0);
	sched_preempt_enable();

	memset(&out, 0, sizeof(out));

	out.ebx	   = iregs->ebx;
	out.ecx	   = iregs->ecx;
	out.edx	   = iregs->edx;
	out.esi	   = iregs->esi;
	out.edi	   = iregs->edi;
	out.ebp	   = iregs->ebp;
	out.eax	   = iregs->eax;
	out.eip	   = iregs->eip & 0xffff;
	out.cs	   = iregs->cs & 0xffff;
	out.eflags = iregs->eflags;
	out.esp	   = iregs->usp;
	out.ss	   = iregs->ss & 0xffff;
	out.es	   = vm86_seg_es;
	out.ds	   = vm86_seg_ds;
	out.fs	   = vm86_seg_fs;
	out.gs	   = vm86_seg_gs;

	error = vm86_user != NULL ? copyout(&vm86_user->regs, &out, sizeof(out)) : -EFAULT;

	*iregs	   = vm86_saved_iregs;
	iregs->eax = error == 0 ? (reg_t)retval : (reg_t)-EFAULT;

	__asm__ __volatile__("pushl $0x23\n\tpopl %%fs\n\tpushl $0x23\n\tpopl %%gs" ::: "memory");
}

int vm86_trap(unsigned int vector, struct iregs* iregs) {
	unsigned int cs;
	unsigned int eip;
	unsigned int i;
	unsigned int ip;
	unsigned int lin;
	unsigned int opcode;

	if(!vm86_active) return 0;
	if(!(iregs->eflags & 0x20000)) return 0; /* not a VM86 trap */

	if(vector == 14) {
		/* Page fault in the real-mode address space. */
		vm86_finish(iregs, VM86_UNKNOWN);
		return 1;
	}

	if(vector == 3) {
		vm86_finish(iregs, VM86_TRAP + (3 << 8));
		return 1;
	}

	if(vector == 1) {
		vm86_finish(iregs, VM86_TRAP + (1 << 8));
		return 1;
	}

	if(vector != 13) {
		if(vector < 32) vm86_finish(iregs, VM86_UNKNOWN);

		return 1;
	}

	cs  = iregs->cs & 0xffff;
	eip = iregs->eip & 0xffff;
	lin = (cs << 4) + eip;

	if(lin >= VM86_LOW_TOP) {
		vm86_finish(iregs, VM86_UNKNOWN);
		return 1;
	}

	ip = eip;

	for(i = 0; i < 15; i++) {
		opcode = *(volatile unsigned char*)((cs << 4) + ip);

		if(opcode == 0x66 || opcode == 0x67 || opcode == 0x2e || opcode == 0x36 || opcode == 0x3e ||
		   opcode == 0x26 || opcode == 0x64 || opcode == 0x65 || opcode == 0xf0 || opcode == 0xf2 ||
		   opcode == 0xf3) {
			ip = (ip + 1) & 0xffff;

			if(((cs << 4) + ip) >= VM86_LOW_TOP) {
				vm86_finish(iregs, VM86_UNKNOWN);
				return 1;
			}

			continue;
		}

		break;
	}

	if(i == 15) {
		vm86_finish(iregs, VM86_UNKNOWN);
		return 1;
	}

	switch(opcode) {
	case 0xf4: /* hlt: normal completion */
		iregs->eip = ip;
		vm86_finish(iregs, VM86_SIGNAL);
		return 1;
	case 0xcd:
	{ /* int imm8 */
		unsigned int lin2 = (cs << 4) + ((ip + 1) & 0xffff);
		unsigned int n;

		if(lin2 >= VM86_LOW_TOP) {
			vm86_finish(iregs, VM86_UNKNOWN);
			return 1;
		}

		n = *(volatile unsigned char*)lin2;

		iregs->eip = (ip + 2) & 0xffff;
		vm86_finish(iregs, VM86_INTx + (int)(n << 8));
		return 1;
	}
	case 0xfa: /* cli */
		iregs->eflags &= ~0x200U;
		iregs->eip = (ip + 1) & 0xffff;
		return 1;
	case 0xfb: /* sti */
		iregs->eflags |= 0x200U;
		iregs->eip = (ip + 1) & 0xffff;
		return 1;
	default:
		vm86_finish(iregs, VM86_UNKNOWN);
		return 1;
	}
}

int sys_vm86(struct iregs* iregs, unsigned long cmd, unsigned long arg) {
	struct vm86_struct info;
	unsigned char	   stub[32];
	unsigned char*	   p;
	proc_t*		   proc;
	unsigned int	   cs;
	unsigned int	   eip;
	unsigned int	   ss;
	int		   error;

	proc = proc_current();

	if(proc == NULL || proc->pmap == NULL || proc->pmap == pmap_kernel()) return -EPERM;

	if(cmd == VM86_PLUS_INSTALL_CHECK) {
		if(pmap_map_user(proc->pmap, (void*)0, VM86_LOW_TOP) != 0) return -ENOMEM;
		return 0;
	}

	if(cmd != VM86_ENTER && cmd != VM86_ENTER_NO_BYPASS) return -ENOSYS;

	if(vm86_active) return -EPERM;
	if(arg == 0) return -EINVAL;

	if(pmap_map_user(proc->pmap, (void*)0, VM86_LOW_TOP) != 0) return -ENOMEM;

	error = copyin(&info, (void*)arg, sizeof(info));
	if(error != 0) return -error;

	cs  = info.regs.cs & 0xffff;
	eip = info.regs.eip & 0xffff;
	ss  = info.regs.ss & 0xffff;

	/* VM86 cannot address anything above the low 1MB. */
	if(cs > 0xf000 || ss > 0xf000) return -EINVAL;
	if(((unsigned int)cs << 4) + eip >= VM86_LOW_TOP) return -EINVAL;

	memset(&vm86_ctx, 0, sizeof(vm86_ctx));

	vm86_ctx.eax	= info.regs.eax;
	vm86_ctx.ebx	= info.regs.ebx;
	vm86_ctx.ecx	= info.regs.ecx;
	vm86_ctx.edx	= info.regs.edx;
	vm86_ctx.esi	= info.regs.esi;
	vm86_ctx.edi	= info.regs.edi;
	vm86_ctx.ebp	= info.regs.ebp;
	vm86_ctx.eflags = VM86_EFLAGS | ((unsigned int)info.regs.eflags & VM86_EFLAGS_MASK);
	vm86_ctx.eip	= 0;
	vm86_ctx.cs	= VM86_STUB_SEG;
	vm86_ctx.esp	= info.regs.esp & 0xffff;
	vm86_ctx.ss	= ss;

	p    = stub;
	*p++ = 0x60;				     /* pusha */
	p    = vm86_emit_seg(p, 0xd8, info.regs.ds); /* ds */
	p    = vm86_emit_seg(p, 0xc0, info.regs.es); /* es */
	p    = vm86_emit_seg(p, 0xe0, info.regs.fs); /* fs */
	p    = vm86_emit_seg(p, 0xe8, info.regs.gs); /* gs */
	*p++ = 0x61;				     /* popa */
	*p++ = 0xea;				     /* jmp far imm16:imm16 */
	*p++ = info.regs.eip & 0xff;
	*p++ = ((unsigned int)info.regs.eip >> 8) & 0xff;
	*p++ = info.regs.cs & 0xff;
	*p++ = ((unsigned int)info.regs.cs >> 8) & 0xff;

	memcpy((void*)VM86_STUB_PHYS, stub, (size_t)(p - stub));

	vm86_seg_ds = info.regs.ds & 0xffff;
	vm86_seg_es = info.regs.es & 0xffff;
	vm86_seg_fs = info.regs.fs & 0xffff;
	vm86_seg_gs = info.regs.gs & 0xffff;

	vm86_saved_iregs = *iregs;
	vm86_user	 = (struct vm86_struct*)arg;
	vm86_active	 = 1;

	i386_vm86_iomap(1);
	sched_preempt_disable();

	_vm86_enter(&vm86_ctx);

	i386_vm86_iomap(0);
	sched_preempt_enable();

	vm86_active = 0;

	return -EIO;
}
