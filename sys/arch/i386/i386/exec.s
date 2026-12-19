.section .text

# void _exec_jump(void* frame, unsigned int entry, unsigned int argc, unsigned int argv)
.global _exec_jump
_exec_jump:
	movl $0x23, %eax	# I386_SEG_UDATA
	movl %eax, %ds
	movl %eax, %es
	movl $0x33, %eax	# TLS/gs user data selector
	movl %eax, %gs

	movl 4(%esp), %ecx	# frame
	movl 8(%esp), %eax	# entry

	pushfl
	popl %edx
	orl $0x200, %edx	# interrupts on
	andl $0xfffd8bff, %edx	# IOPL 0, no VM/NT/DF

	pushl $0x23		# ss
	pushl %ecx		# user esp = frame
	pushl %edx		# eflags
	pushl $0x1b		# cs = I386_SEG_UCODE
	pushl %eax		# eip = entry
	iret

.global _exec_trampoline
.global _exec_trampoline_end

_exec_trampoline:
	movl %eax, %ebx		# status argument
	movl $1, %eax		# SYS_exit
	int $0x80
1:
	jmp 1b
_exec_trampoline_end:

.section .note.GNU-stack,"",@progbits
