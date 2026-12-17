	.section .text

# int ___libc_atomic_xchg(volatile int* ptr, int value)
	.global ___libc_atomic_xchg
___libc_atomic_xchg:
	ldconst -1, r4
	mov g0, r5
	atmod r4, g1, r5
	mov r5, g0
	ret

# int ___libc_atomic_cas(volatile int* ptr, int old, int new)
	.global ___libc_atomic_cas
___libc_atomic_cas:
	ldconst 0, r4
	mov g0, r5
	atmod r4, r4, r5
	cmpobe g1, r5, 1f
	ldconst 0, g0
	ret
1:
	ldconst -1, r4
	mov g0, r5
	atmod r4, g2, r5
	cmpobe g1, r5, 2f
	ldconst 0, g0
	ret
2:
	ldconst 1, g0
	ret

# int ___libc_atomic_add(volatile int* ptr, int value) - returns old value
	.global ___libc_atomic_add
___libc_atomic_add:
	ldconst 0, r4
	mov g0, r5
	atmod r4, r4, r5
	addo g1, r5, r6
	ldconst -1, r4
	mov g0, r7
	atmod r4, r6, r7
	cmpobe r5, r7, 1f
	b ___libc_atomic_add
1:
	mov r5, g0
	ret

# int ___libc_atomic_load(volatile int* ptr)
	.global ___libc_atomic_load
___libc_atomic_load:
	ld (g0), g0
	ret

# void ___libc_atomic_store(volatile int* ptr, int value)
	.global ___libc_atomic_store
___libc_atomic_store:
	st g1, (g0)
	ret
