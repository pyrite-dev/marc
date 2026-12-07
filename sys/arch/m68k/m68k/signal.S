.text

	.globl	_signal_trampoline
	.globl	_signal_trampoline_end

_signal_trampoline:
	movel	%d0,%sp@-
	jsr	(%a0)
	addql	#4,%sp

	moveq	#36,%d0		/* SYS_sigreturn */
	trap	#0
1:	bra	1b

_signal_trampoline_end:
