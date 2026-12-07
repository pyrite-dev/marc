	.text

	.globl	setjmp
	.globl	longjmp

setjmp:
	movel	4(%sp),%a0
	moveml	%d2-%d7,(%a0)
	moveml	%a2-%a6,24(%a0)
	lea	4(%sp),%a1
	movel	%a1,44(%a0)
	movel	(%sp),%a1
	movel	%a1,48(%a0)
	moveq	#0,%d0
	rts

longjmp:
	movel	4(%sp),%a0
	movel	8(%sp),%d0
	tstl	%d0
	bne	1f
	moveq	#1,%d0
1:
	moveml	(%a0),%d2-%d7
	moveml	24(%a0),%a2-%a6
	movel	44(%a0),%a1
	movel	%a1,%sp
	movel	48(%a0),%a0
	jmp	(%a0)

.globl	_setjmp
.globl	_longjmp
.set	_setjmp, setjmp
.set	_longjmp, longjmp
