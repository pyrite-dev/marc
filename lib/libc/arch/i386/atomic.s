.section .text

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

.section .note.GNU-stack,"",@progbits
