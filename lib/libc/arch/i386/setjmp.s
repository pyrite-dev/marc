.section .text

.global setjmp
.global longjmp
.type setjmp,@function
.type longjmp,@function
.set _setjmp, setjmp
.set _longjmp, longjmp
.type _setjmp,@function
.type _longjmp,@function

setjmp:
	movl 4(%esp), %ecx	# the jmp_buf
	movl %ebx, 0(%ecx)
	movl %esi, 4(%ecx)
	movl %edi, 8(%ecx)
	movl %ebp, 12(%ecx)
	leal 4(%esp), %eax	# the caller's stack pointer
	movl %eax, 16(%ecx)
	movl (%esp), %eax	# the return address
	movl %eax, 20(%ecx)
	xorl %eax, %eax
	ret
.size setjmp, longjmp - setjmp

longjmp:
	movl 4(%esp), %ecx	# the jmp_buf
	movl 8(%esp), %eax	# the value to return
	testl %eax, %eax
	jne 1f
	movl $1, %eax		# a zero value becomes 1
1:
	movl 0(%ecx), %ebx
	movl 4(%ecx), %esi
	movl 8(%ecx), %edi
	movl 12(%ecx), %ebp
	movl 16(%ecx), %esp
	movl 20(%ecx), %ecx	# the saved return address
	jmp *%ecx
.size longjmp, . - longjmp
.size _setjmp, longjmp - setjmp
.size _longjmp, . - longjmp

.section .note.GNU-stack,"",@progbits
