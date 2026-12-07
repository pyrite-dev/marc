.section .text

.global _spinlock_trylock
.global _spinlock_unlock

_spinlock_trylock:
	movl 4(%esp), %ecx
	movl $1, %eax
	xchgl %eax, (%ecx)
	testl %eax, %eax
	sete %al
	movzbl %al, %eax
	ret

_spinlock_unlock:
	movl 4(%esp), %eax
	movl $0, (%eax)
	ret

.section .note.GNU-stack,"",@progbits
