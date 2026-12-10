	.text
	.global _start
_start:
	movl	%esp,%ebp		/* original stack pointer */
	movl	4(%esp),%esi		/* argc */
	movl	8(%esp),%edi		/* argv */
	movl	12(%esp),%ebx		/* envp */

	movl	16(%esp),%ecx		/* auxv */
	testl	%ecx,%ecx
	je	9f

3:	movl	(%ecx),%eax		/* tag */
	movl	4(%ecx),%edx		/* value */
	addl	$8,%ecx
	testl	%eax,%eax
	je	9f
	cmpl	$7,%eax			/* AT_BASE */
	jne	3b

	pushl	%edx
	call	ldso_self_reloc
	addl	$4,%esp
	testl	%eax,%eax
	jne	9f

	pushl	16(%ebp)		/* auxv */
	pushl	%ebx			/* envp */
	pushl	%edi			/* argv */
	pushl	%esi			/* argc */
	call	ldso_main
	addl	$16,%esp
	testl	%eax,%eax
	je	9f

	movl	%ebp,%esp
	jmp	*%eax

9:	movl	$1,%eax			/* SYS_exit */
	movl	$127,%ebx
	int	$0x80
	jmp	9b

	.section .note.GNU-stack,"",@progbits
