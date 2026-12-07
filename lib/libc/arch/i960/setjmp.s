.section .text
.global _setjmp
.global _longjmp

_setjmp:
	flushreg
	st pfp, (g0)
	ld 8(pfp), r4
	st r4, 4(g0)
	ld 4(pfp), r4
	st r4, 8(g0)
	st g8, 12(g0)
	st g9, 16(g0)
	st g10, 20(g0)
	st g11, 24(g0)
	st g12, 28(g0)
	mov 0, g0
	ret

_longjmp:
	ld (g0), r4
	ld 4(g0), r5
	ld 12(g0), g8
	ld 16(g0), g9
	ld 20(g0), g10
	ld 24(g0), g11
	ld 28(g0), g12

	cmpobe 0, g1, 1f
	mov g1, g0
	b 2f
1:
	mov 1, g0
2:
	flushreg
	andnot 7, r4, r6
	st r5, 8(r6)
	mov r4, pfp
	ret

.global __setjmp
.global __longjmp
.set __setjmp, _setjmp
.set __longjmp, _longjmp
