.section .text
.global __pthread_clone

# int __pthread_clone(void* stack, struct pthread* p, int* tid)
__pthread_clone:
	mov g2, g3
	mov g1, g5
	mov g0, g2
	ldconst 0x190f00, g1
	ldconst 0, g4
	ldconst 105, g0
	calls 0
	cmpobe 0, g0, 1f
	ret
1:
	ld 36(g5), g0
	ld 40(g5), g1
	lda __pthread_entry, g13
	mov 0, g14
	callx 0(g13)
	ret
