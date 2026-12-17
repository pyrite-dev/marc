	.section .text

	.globl feclearexcept
	.type feclearexcept,@function
feclearexcept:
	movl 4(%esp), %ecx
	andl $0x3f, %ecx
	subl $28, %esp
	fnstenv (%esp)
	notl %ecx
	andb %cl, 4(%esp)
	fldenv (%esp)
	addl $28, %esp
	xorl %eax, %eax
	ret

	.globl feraiseexcept
	.type feraiseexcept,@function
feraiseexcept:
	movl 4(%esp), %ecx
	andl $0x3f, %ecx
	testl %ecx, %ecx
	jz 1f
	subl $28, %esp
	fnstenv (%esp)
	orb %cl, 4(%esp)
	fldenv (%esp)
	addl $28, %esp
1:
	xorl %eax, %eax
	ret

	.globl fetestexcept
	.type fetestexcept,@function
fetestexcept:
	movl 4(%esp), %ecx
	andl $0x3f, %ecx
	xorl %eax, %eax
	fnstsw %ax
	andl %ecx, %eax
	ret

	.globl fegetround
	.type fegetround,@function
fegetround:
	subl $4, %esp
	fnstcw (%esp)
	movzwl (%esp), %eax
	addl $4, %esp
	andl $0xc00, %eax
	ret

	.globl fesetround
	.type fesetround,@function
fesetround:
	movl 4(%esp), %ecx
	andl $0xc00, %ecx
	subl $4, %esp
	fnstcw (%esp)
	movzwl (%esp), %eax
	andl $0xfffff3ff, %eax
	orl %ecx, %eax
	movw %ax, (%esp)
	fldcw (%esp)
	addl $4, %esp
	xorl %eax, %eax
	ret

	.globl fegetexceptflag
	.type fegetexceptflag,@function
fegetexceptflag:
	movl 4(%esp), %edx
	movl 8(%esp), %ecx
	testl %edx, %edx
	jz 1f
	andl $0x3f, %ecx
	xorl %eax, %eax
	fnstsw %ax
	andl %ecx, %eax
	movw %ax, (%edx)
	xorl %eax, %eax
	ret
1:
	movl $-1, %eax
	ret

	.globl fesetexceptflag
	.type fesetexceptflag,@function
fesetexceptflag:
	movl 4(%esp), %edx
	movl 8(%esp), %ecx
	testl %edx, %edx
	jz 1f
	andl $0x3f, %ecx
	subl $28, %esp
	fnstenv (%esp)
	movzwl (%edx), %eax
	andl %ecx, %eax
	notl %ecx
	andb %cl, 4(%esp)
	orb %al, 4(%esp)
	fldenv (%esp)
	addl $28, %esp
	xorl %eax, %eax
	ret
1:
	movl $-1, %eax
	ret

	.globl fegetenv
	.type fegetenv,@function
fegetenv:
	movl 4(%esp), %ecx
	testl %ecx, %ecx
	jz 1f
	fnstenv (%ecx)
	xorl %eax, %eax
	ret
1:
	movl $-1, %eax
	ret

	.globl fesetenv
	.type fesetenv,@function
fesetenv:
	movl 4(%esp), %ecx
	cmpl $-1, %ecx
	je 2f
	testl %ecx, %ecx
	jz 1f
	fldenv (%ecx)
	xorl %eax, %eax
	ret
2:
	fninit
	xorl %eax, %eax
	ret
1:
	movl $-1, %eax
	ret

	.globl feholdexcept
	.type feholdexcept,@function
feholdexcept:
	movl 4(%esp), %ecx
	testl %ecx, %ecx
	jz 1f
	fnstenv (%ecx)
	fnclex
	subl $4, %esp
	fnstcw (%esp)
	orw $0x3f, (%esp)
	fldcw (%esp)
	addl $4, %esp
	xorl %eax, %eax
	ret
1:
	movl $-1, %eax
	ret

	.globl feupdateenv
	.type feupdateenv,@function
feupdateenv:
	movl 4(%esp), %ecx
	xorl %edx, %edx
	fnstsw %ax
	movzwl %ax, %edx
	andl $0x3f, %edx
	cmpl $-1, %ecx
	je 2f
	testl %ecx, %ecx
	jz 1f
	fldenv (%ecx)
	jmp 3f
2:
	fninit
3:
	testl %edx, %edx
	jz 4f
	subl $28, %esp
	fnstenv (%esp)
	orb %dl, 4(%esp)
	fldenv (%esp)
	addl $28, %esp
4:
	xorl %eax, %eax
	ret
1:
	movl $-1, %eax
	ret

	.section .note.GNU-stack,"",@progbits
