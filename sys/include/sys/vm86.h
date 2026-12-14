#ifndef __SYS_VM86_H__
#define __SYS_VM86_H__

#include <sys/cdefs.h>

#include <stddef.h>

#define BIOSSEG 0x0f000

#define CPU_086 0
#define CPU_186 1
#define CPU_286 2
#define CPU_386 3
#define CPU_486 4
#define CPU_586 5

#define VM86_TYPE(retval) ((retval) & 0xff)
#define VM86_ARG(retval)  ((retval) >> 8)

#define VM86_SIGNAL  0 /* return due to signal */
#define VM86_UNKNOWN 1 /* unhandled GP fault */
#define VM86_INTx    2 /* int x instruction (ARG = x) */
#define VM86_STI     3 /* sti/popf/iret enabled virtual interrupts */

#define VM86_PICRETURN 4 /* return due to pending PIC request */
#define VM86_TRAP      6 /* return due to DOS-debugger request */

#define VM86_PLUS_INSTALL_CHECK 0
#define VM86_ENTER		1
#define VM86_ENTER_NO_BYPASS	2
#define VM86_REQUEST_IRQ	3
#define VM86_FREE_IRQ		4
#define VM86_GET_IRQ_BITS	5
#define VM86_GET_AND_RESET_IRQ	6

#define VM86_SCREEN_BITMAP 0x0001

struct vm86_regs {
	long	       ebx;
	long	       ecx;
	long	       edx;
	long	       esi;
	long	       edi;
	long	       ebp;
	long	       eax;
	long	       __null_ds;
	long	       __null_es;
	long	       __null_fs;
	long	       __null_gs;
	long	       orig_eax;
	long	       eip;
	unsigned short cs, __csh;
	long	       eflags;
	long	       esp;
	unsigned short ss, __ssh;
	/* specific to vm86: */
	unsigned short es, __esh;
	unsigned short ds, __dsh;
	unsigned short fs, __fsh;
	unsigned short gs, __gsh;
};

struct revectored_struct {
	unsigned long __map[8]; /* 256 bits */
};

struct vm86_info_struct {
	unsigned long force_return_for_pic : 1;
	unsigned long vm86dbg_active : 1;
	unsigned long vm86dbg_TFpendig : 1;
	unsigned long unused : 28;
	unsigned long is_vm86pus : 1;
	unsigned char vm86dbg_intxxtab[32];
};

struct vm86_struct {
	struct vm86_regs	 regs;
	unsigned long		 flags;
	unsigned long		 screen_bitmap;
	unsigned long		 cpu_type;
	struct revectored_struct int_revectored;
	struct revectored_struct int21_revectored;
	struct vm86_info_struct	 info;
};

__BEGIN_EXTERN_C__

int vm86(unsigned long cmd, struct vm86_struct* info);

__END_EXTERN_C__

#ifdef __KERNEL__
struct iregs;

int sys_vm86(struct iregs* iregs, unsigned long cmd, unsigned long arg);
int vm86_trap(unsigned int vector, struct iregs* iregs);

/* buffers must live below 1MB */
struct vm86_bios_regs {
	unsigned int   eax;
	unsigned int   ebx;
	unsigned int   ecx;
	unsigned int   edx;
	unsigned int   esi;
	unsigned int   edi;
	unsigned int   ebp;
	unsigned short ds;
	unsigned short es;
};

int vm86_bios_int(int vector, struct vm86_bios_regs* regs);
#endif

#endif
