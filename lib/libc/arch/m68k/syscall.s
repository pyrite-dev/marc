	.text

	.globl	_syscall
_syscall:
	moveml	%d2-%d6,%sp@-
	movel	24(%sp),%d0
	movel	28(%sp),%d1
	movel	32(%sp),%d2
	movel	36(%sp),%d3
	movel	40(%sp),%d4
	movel	44(%sp),%d5
	movel	48(%sp),%d6
	trap	#0
	moveml	%sp@+,%d2-%d6
	rts
