.section .text

# on 386, we fall back to SYS_atomic
atomic_detect:
	pushfl
	popl %eax
	movl %eax, %ecx
	xorl $0x200000, %eax	# EFLAGS ID bit
	pushl %eax
	popfl
	pushfl
	popl %eax
	pushl %ecx
	popfl
	xorl %ecx, %eax
	testl $0x200000, %eax
	je 1f
	movb $1, atomic_native
	ret
1:
	movb $2, atomic_native
	ret

# int __libc_atomic_xchg(volatile int* ptr, int value)
.global __libc_atomic_xchg
.type __libc_atomic_xchg,@function
__libc_atomic_xchg:
	movl 4(%esp), %ecx
	movl 8(%esp), %eax
	xchgl %eax, (%ecx)
	ret
.size __libc_atomic_xchg, . - __libc_atomic_xchg

# int __libc_atomic_cas(volatile int* ptr, int old, int new)
.global __libc_atomic_cas
.type __libc_atomic_cas,@function
__libc_atomic_cas:
	movl %cs, %eax
	testl $3, %eax
	jnz 3f
	# kernel...
	pushfl
	cli
	movl 8(%esp), %ecx
	movl (%ecx), %eax
	cmpl 12(%esp), %eax
	jne 4f
	movl 16(%esp), %eax
	movl %eax, (%ecx)
	movl $1, %eax
	popfl
	ret
4:
	xorl %eax, %eax
	popfl
	ret
3:
	cmpb $1, atomic_native
	je 1f
	cmpb $2, atomic_native
	je 2f
	call atomic_detect
	cmpb $1, atomic_native
	je 1f
2:
	pushl %ebx
	pushl %esi
	movl 12(%esp), %ebx	# ptr
	movl $0, %ecx		# ATOMIC_CAS
	movl 16(%esp), %edx	# old
	movl 20(%esp), %esi	# new
	movl $123, %eax		# SYS_atomic
	int $0x80
	popl %esi
	popl %ebx
	ret
1:
	movl 4(%esp), %ecx
	movl 8(%esp), %eax
	movl 12(%esp), %edx
	lock cmpxchgl %edx, (%ecx)
	sete %al
	movzbl %al, %eax
	ret
.size __libc_atomic_cas, . - __libc_atomic_cas

# int __libc_atomic_add(volatile int* ptr, int value) - returns old value
.global __libc_atomic_add
.type __libc_atomic_add,@function
__libc_atomic_add:
	movl %cs, %eax
	testl $3, %eax
	jnz 3f
	pushfl
	cli
	movl 8(%esp), %ecx
	movl (%ecx), %eax
	movl %eax, %edx
	addl 12(%esp), %edx
	movl %edx, (%ecx)
	popfl
	ret
3:
	cmpb $1, atomic_native
	je 1f
	cmpb $2, atomic_native
	je 2f
	call atomic_detect
	cmpb $1, atomic_native
	je 1f
2:
	pushl %ebx
	pushl %esi
	movl 12(%esp), %ebx	# ptr
	movl $1, %ecx		# ATOMIC_ADD
	movl 16(%esp), %edx	# value
	xorl %esi, %esi
	movl $123, %eax		# SYS_atomic
	int $0x80
	popl %esi
	popl %ebx
	ret
1:
	movl 4(%esp), %ecx
	movl 8(%esp), %eax
	lock xaddl %eax, (%ecx)
	ret
.size __libc_atomic_add, . - __libc_atomic_add

# int __libc_atomic_load(volatile int* ptr)
.global __libc_atomic_load
.type __libc_atomic_load,@function
__libc_atomic_load:
	movl 4(%esp), %ecx
	movl (%ecx), %eax
	ret
.size __libc_atomic_load, . - __libc_atomic_load

# void __libc_atomic_store(volatile int* ptr, int value)
.global __libc_atomic_store
.type __libc_atomic_store,@function
__libc_atomic_store:
	movl 4(%esp), %ecx
	movl 8(%esp), %eax
	xchgl %eax, (%ecx)
	ret
.size __libc_atomic_store, . - __libc_atomic_store

.section .data
atomic_native:
	.byte 0

.section .note.GNU-stack,"",@progbits
