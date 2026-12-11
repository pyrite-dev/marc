	.text
	.globl _start
_start:
	moveal	%sp,%a2			/* original stack pointer */
	movel	4(%sp),%d5		/* argc */
	movel	8(%sp),%d6		/* argv */
	movel	12(%sp),%d7		/* envp */

	movel	16(%sp),%a3		/* auxv */
	movel	%a3,%d3
	tstl	%d3
	beq	9f

	moveal	%a3,%a0
2:	movel	(%a0)+,%d3		/* tag */
	movel	(%a0)+,%d4		/* value */
	tstl	%d3
	beq	9f
	cmpl	#7,%d3			/* AT_BASE */
	bne	2b

	movel	%d4,%sp@-
	bsrw	ldso_self_reloc		/* must not need self-relocation yet */
	addql	#4,%sp
	tstl	%d0
	bne	9f

	movel	16(%a2),%sp@-		/* auxv */
	movel	%d7,%sp@-		/* envp */
	movel	%d6,%sp@-		/* argv */
	movel	%d5,%sp@-		/* argc */
	bsrw	ldso_main
	lea	16(%sp),%sp
	tstl	%d0
	beq	9f

	moveal	%d0,%a1
	moveal	%a2,%sp
	jmp	%a1@

9:	moveq	#1,%d0			/* SYS_exit */
	moveq	#127,%d1
	trap	#0
	bra	9b
