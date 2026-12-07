.section .text

.global _signal_trampoline
.global _signal_trampoline_end

_signal_trampoline:
	pushl %ecx		# signal num
	call *%eax		# the handler
	addl $4, %esp

	movl $36, %eax		# SYS_sigreturn
	int $0x80
1:
	jmp 1b			# not reached
_signal_trampoline_end:

.section .note.GNU-stack,"",@progbits
