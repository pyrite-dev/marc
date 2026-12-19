#ifndef __MACHINE_REGS_H__
#define __MACHINE_REGS_H__

typedef unsigned int reg_t; /* biggest register */

#define I386_SEG_KCODE 0x08
#define I386_SEG_KDATA 0x10
#define I386_SEG_UCODE 0x1b
#define I386_SEG_UDATA 0x23
#define I386_SEG_TSS   0x28

struct iregs {
	reg_t eip;    /* 0 */
	reg_t cs;     /* 4 */
	reg_t eflags; /* 8 */
	reg_t esp;    /* 12 */
	reg_t usp;    /* 16 */
	reg_t ss;     /* 20 */
	reg_t ktop;   /* 24 */
	reg_t edi;    /* 28 */
	reg_t esi;    /* 32 */
	reg_t ebp;    /* 36 */
	reg_t oesp;   /* 40: pushal esp slot, unused */
	reg_t ebx;    /* 44 */
	reg_t edx;    /* 48 */
	reg_t ecx;    /* 52 */
	reg_t eax;    /* 56 */
	reg_t ds;     /* 60 */
	reg_t es;     /* 64 */
	reg_t fs;     /* 68 */
	reg_t gs;     /* 72 */
};

#endif
