.section .text
.global __exec_jump
.global __exec_trampoline
.global __exec_trampoline_end

__exec_jump:
	mov	g1, r4
	mov	g2, r5
	mov	g3, r6
	mov	g0, r7
	mov	r5, g0
	mov	r6, g1
	mov	r4, g2
	mov	r7, pfp
	ret

__exec_trampoline:
	mov	g2, r4
	mov	r3, g2
	callx	0(r4)
	mov	g0, g1
	ldconst	1, g0	/* SYS_exit */
	calls	0
1:
	b	1b
__exec_trampoline_end:
