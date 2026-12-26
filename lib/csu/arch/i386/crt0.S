.section .text
.global _start

#ifdef __KERNEL__
_start:
	cli
	movl $_kernel_stack, %esp

	movl $_bss_start, %edi
	movl $_bss_end, %ecx
	subl %edi, %ecx
	shrl $2, %ecx
	xorl %eax, %eax
	cld
	rep stosl

	call kmain
1:
	jmp 1b

#else

_start:
	call _heap_init

	movl 12(%esp), %eax		/* envp */
	movl %eax, environ

	movl 8(%esp), %eax		/* argv */
	movl (%eax), %eax		/* argv[0] */
	movl %eax, __progname

	pushl 12(%esp)			/* envp */
	pushl 12(%esp)			/* argv (now 4 higher: esp moved) */
	pushl 12(%esp)			/* argc (now 8 higher: esp moved) */
	call main
	addl $12, %esp

	pushl %eax			/* main's return value */
	call exit
1:
	jmp 1b

#endif

.section .note.GNU-stack,"",@progbits
