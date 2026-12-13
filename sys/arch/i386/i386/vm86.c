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

#define VM86_CODE_SEG  0x7000
#define VM86_CODE_OFF  0x0000
#define VM86_CODE_PHYS (VM86_CODE_SEG << 4)

#define VM86_BUF_SEG  0x7100
#define VM86_BUF_PHYS (VM86_BUF_SEG << 4)
#define VM86_BUF_MAX  0x8000

#define VM86_STACK_SEG 0x8000
#define VM86_STACK_ESP 0xfff8

#define VM86_EFLAGS 0x00023202U /* VM | IOPL 3 | IF | reserved */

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
static struct iregs	 vm86_saved_iregs;

static struct vm86_regs* vm86_user_regs;
static void*		 vm86_user_buf;
static size_t		 vm86_buf_len;

static volatile int vm86_active;

void _vm86_enter(struct vm86_context* ctx);

static unsigned int vm86_read16(unsigned int seg, unsigned int off) {
	unsigned int addr = (((seg & 0xffff) << 4) + (off & 0xffff)) & 0xfffff;

	return *(volatile unsigned short*)addr;
}

static void vm86_write16(unsigned int seg, unsigned int off, unsigned int value) {
	unsigned int addr = (((seg & 0xffff) << 4) + (off & 0xffff)) & 0xfffff;

	*(volatile unsigned short*)addr = (unsigned short)value;
}

static unsigned char* vm86_emit_seg(unsigned char* p, unsigned char op, unsigned int value) {
	*p++ = 0xb8; /* mov ax, imm16 */
	*p++ = value & 0xff;
	*p++ = (value >> 8) & 0xff;
	*p++ = 0x8e; /* mov sreg, ax */
	*p++ = op;

	return p;
}

static void vm86_finish(struct iregs* iregs) {
	struct vm86_regs out;
	int		 error;

	memset(&out, 0, sizeof(out));

	out.eax	   = iregs->eax;
	out.ebx	   = iregs->ebx;
	out.ecx	   = iregs->ecx;
	out.edx	   = iregs->edx;
	out.esi	   = iregs->esi;
	out.edi	   = iregs->edi;
	out.ebp	   = iregs->ebp;
	out.eflags = iregs->eflags;
	out.ds	   = iregs->ds;
	out.es	   = iregs->es;

	if(vm86_buf_len != 0 && vm86_user_buf != NULL) copyout(vm86_user_buf, (void*)VM86_BUF_PHYS, vm86_buf_len);

	error = vm86_user_regs != NULL ? copyout(vm86_user_regs, &out, sizeof(out)) : -EFAULT;

	vm86_active = 0;

	i386_vm86_iomap(0);
	sched_preempt_enable();

	*iregs	    = vm86_saved_iregs;
	iregs->eax  = error == 0 ? 0 : -EFAULT;

	__asm__ __volatile__("pushl $0x23\n\tpopl %%fs\n\tpushl $0x23\n\tpopl %%gs" ::: "memory");
}

int vm86_trap(unsigned int vector, struct iregs* iregs) {
	unsigned int cs, eip, lin;
	unsigned char opcode;

	if(!vm86_active) return 0;

	cs  = iregs->cs & 0xffff;
	eip = iregs->eip & 0xffff;

	if(vector != 13) return 0;

	lin    = ((cs << 4) + eip) & 0xfffff;
	opcode = *(volatile unsigned char*)lin;

	if(cs == VM86_CODE_SEG && opcode == 0xf4) {
		vm86_finish(iregs);
		return 1;
	}

	if(opcode == 0xcd) {
		unsigned int n     = *(volatile unsigned char*)((lin + 1) & 0xfffff);
		unsigned int newip = vm86_read16(0, n * 4);
		unsigned int newcs = vm86_read16(0, n * 4 + 2);
		unsigned int sp    = iregs->usp & 0xffff;
		unsigned int ss    = iregs->ss & 0xffff;
		unsigned int flags = iregs->eflags & 0xffff;

		if(newip == 0 && newcs == 0) return 0;

		sp = (sp - 6) & 0xffff;

		vm86_write16(ss, sp, (eip + 2) & 0xffff);
		vm86_write16(ss, (sp + 2) & 0xffff, cs);
		vm86_write16(ss, (sp + 4) & 0xffff, flags);

		iregs->usp    = sp;
		iregs->ss     = ss;
		iregs->cs     = newcs;
		iregs->eip    = newip;
		iregs->eflags = (iregs->eflags & ~0x300U) | 0x20000U;

		return 1;
	}

	if(opcode == 0xfa) {
		iregs->eflags &= ~0x200U;
		iregs->eip = (eip + 1) & 0xffff;
		return 1;
	}

	if(opcode == 0xfb) {
		iregs->eflags |= 0x200U;
		iregs->eip = (eip + 1) & 0xffff;
		return 1;
	}

	return 0;
}

int sys_vm86(struct iregs* iregs, int intno, struct vm86_regs* regs, void* buffer, size_t buflen) {
	struct vm86_regs kr;
	proc_t*		 proc;
	unsigned int	 ip, cs;
	int		 error;

	proc = proc_current();

	if(proc == NULL || proc->pmap == NULL || proc->pmap == pmap_kernel()) return -EPERM;
	if(vm86_active) return -EBUSY;
	if(regs == NULL || intno < 0 || intno > 255) return -EINVAL;
	if(buflen > VM86_BUF_MAX) return -EINVAL;
	if(buflen != 0 && buffer == NULL) return -EINVAL;

	if(pmap_map_user(proc->pmap, (void*)0, 0x100000) != 0) return -ENOMEM;

	error = copyin(&kr, regs, sizeof(kr));
	if(error != 0) return -error;

	if(buflen != 0) {
		error = copyin((void*)VM86_BUF_PHYS, buffer, buflen);
		if(error != 0) return -error;
	}

	ip = vm86_read16(0, (unsigned int)intno * 4);
	cs = vm86_read16(0, (unsigned int)intno * 4 + 2);

	if(ip == 0 && cs == 0) return -ENOSYS;

	memset(&vm86_ctx, 0, sizeof(vm86_ctx));

	vm86_ctx.eax	= kr.eax;
	vm86_ctx.ebx	= kr.ebx;
	vm86_ctx.ecx	= kr.ecx;
	vm86_ctx.edx	= kr.edx;
	vm86_ctx.esi	= kr.esi;
	vm86_ctx.edi	= kr.edi;
	vm86_ctx.ebp	= kr.ebp;
	vm86_ctx.eflags = VM86_EFLAGS;
	vm86_ctx.ds	= kr.ds != 0 ? kr.ds : VM86_CODE_SEG;
	vm86_ctx.es	= kr.es != 0 ? kr.es : VM86_CODE_SEG;
	vm86_ctx.fs	= kr.fs != 0 ? kr.fs : vm86_ctx.ds;
	vm86_ctx.gs	= kr.gs != 0 ? kr.gs : vm86_ctx.es;
	vm86_ctx.eip	= 0;
	vm86_ctx.cs	= VM86_CODE_SEG;
	vm86_ctx.esp	= VM86_STACK_ESP;
	vm86_ctx.ss	= VM86_STACK_SEG;

	{
		unsigned char  code[32];
		unsigned char* p = code;

		*p++ = 0x50; /* push ax: preserve the BIOS call number */
		p = vm86_emit_seg(p, 0xd8, vm86_ctx.ds); /* ds */
		p = vm86_emit_seg(p, 0xc0, vm86_ctx.es); /* es */
		p = vm86_emit_seg(p, 0xe0, vm86_ctx.fs); /* fs */
		p = vm86_emit_seg(p, 0xe8, vm86_ctx.gs); /* gs */

		*p++ = 0x58; /* pop ax */
		*p++ = 0xcd; /* int imm8 */
		*p++ = intno;
		*p++ = 0xf4; /* hlt completion marker */

		memcpy((void*)VM86_CODE_PHYS, code, (size_t)(p - code));
	}

	vm86_saved_iregs = *iregs;
	vm86_user_regs	 = regs;
	vm86_user_buf	 = buffer;
	vm86_buf_len	 = buflen;
	vm86_active	 = 1;

	i386_vm86_iomap(1);
	sched_preempt_disable();

	_vm86_enter(&vm86_ctx);

	i386_vm86_iomap(0);
	sched_preempt_enable();

	vm86_active = 0;

	return -EIO;
}
