	.text

	.globl	_exec_jump
	.globl	_exec_trampoline
	.globl	_exec_trampoline_end

_exec_jump:
	movel	4(%sp),%a0		/* user stack */
	movel	8(%sp),%a1		/* entry point */
	movel	12(%sp),%d0		/* argc */
	movel	16(%sp),%d1		/* argv */

	movel	%a0,%usp

#if defined(__mc68020__) || defined(__mc68030__) || defined(__mc68040__) || defined(__mc68060__)
	clrw	-(%sp)			/* format word */
#endif
	movel	%a1,-(%sp)		/* user PC */
	movew	#0x0000,-(%sp)		/* user SR */
	rte

_exec_trampoline:
	movel	%d0,%d1			/* exit status */
	moveq	#1,%d0			/* SYS_exit */
	trap	#0
1:	bra	1b
_exec_trampoline_end:
