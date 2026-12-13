# struct vm86_context offsets
.set VM86_EAX,    0
.set VM86_EBX,    4
.set VM86_ECX,    8
.set VM86_EDX,    12
.set VM86_ESI,    16
.set VM86_EDI,    20
.set VM86_EBP,    24
.set VM86_EFLAGS, 28
.set VM86_EIP,    48
.set VM86_CS,     52
.set VM86_ESP,    56
.set VM86_SS,     60

.section .text

# void _vm86_enter(struct vm86_context* ctx);
.global _vm86_enter
_vm86_enter:
	movl 4(%esp), %eax

	cli

	pushl VM86_SS(%eax)
	pushl VM86_ESP(%eax)
	pushl VM86_EFLAGS(%eax)
	pushl VM86_CS(%eax)
	pushl VM86_EIP(%eax)

	movl VM86_EBX(%eax), %ebx
	movl VM86_ECX(%eax), %ecx
	movl VM86_EDX(%eax), %edx
	movl VM86_ESI(%eax), %esi
	movl VM86_EDI(%eax), %edi
	movl VM86_EBP(%eax), %ebp
	movl VM86_EAX(%eax), %eax

	iret

.section .note.GNU-stack,"",@progbits
