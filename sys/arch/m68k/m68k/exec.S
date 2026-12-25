	.text

	.globl	_exec_jump_stack
	.globl	_exec_trampoline
	.globl	_exec_trampoline_end

_exec_jump_stack:
	movel	4(%sp),%a0		/* user stack */
	movel	8(%sp),%a1		/* entry point */
	movel	12(%sp),%d0		/* argc */
	movel	16(%sp),%d1		/* argv */
	movel	20(%sp),%a2		/* kernel stack top */

	movel	%a0,%usp
	movel	%a2,%sp

	cmpl	#68010,m68k_cpu
	blt	9f
	clrw	-(%sp)			/* format word */
9:
	movel	%a1,-(%sp)		/* user PC */
	movew	#0x0000,-(%sp)		/* user SR */
	rte

_exec_trampoline:
	movel	%d0,%d1			/* exit status */
	moveq	#1,%d0			/* SYS_exit */
	trap	#0
1:	bra	1b
_exec_trampoline_end:
