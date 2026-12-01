	.altmacro

	/* thread_context_t / struct iregs layout */
	.set	CTX_SIZE, 76
	.set	CTX_SP, 60
	.set	CTX_SR, 64
	.set	CTX_PC, 68
	.set	CTX_USP, 72

	/*
	 * 68010 and later push a format word ahead of SR/PC; 68000 pushes
	 * just SR and PC.
	 */
#if defined(__mc68020__) || defined(__mc68030__) || defined(__mc68040__) || defined(__mc68060__)
	.set	FRAME_SIZE, 8
	.set	FRAME_SR, 0
	.set	FRAME_PC, 2
#else
	.set	FRAME_SIZE, 6
	.set	FRAME_SR, 0
	.set	FRAME_PC, 2
#endif

	.macro SAVE_CONTEXT
	oriw	#0x0700,%sr
	clrl	_m68k_user_mode
	lea	-CTX_SIZE(%sp),%sp
	moveml	%d0-%d7/%a0-%a6,(%sp)
	lea	CTX_SIZE(%sp),%a0
	moveq	#0,%d0
	movew	FRAME_SR(%a0),%d0
	movel	%d0,CTX_SR(%sp)
	movel	FRAME_PC(%a0),%d0
	movel	%d0,CTX_PC(%sp)
	lea	FRAME_SIZE(%a0),%a1
	movel	%a1,CTX_SP(%sp)
	movel	%usp,%a0
	movel	%a0,CTX_USP(%sp)
	.endm

	.macro RESTORE_CONTEXT
	movel	CTX_SP(%sp),%a0
	movel	CTX_USP(%sp),%a1
	movel	%a1,%usp
	moveml	4(%sp),%d1-%d7
	moveml	36(%sp),%a1-%a6
#if defined(__mc68020__) || defined(__mc68030__) || defined(__mc68040__) || defined(__mc68060__)
	clrw	-(%a0)			/* format word sits above SR/PC */
#endif
	movel	CTX_PC(%sp),%d0
	movel	%d0,-(%a0)
	movel	CTX_SR(%sp),%d0
	movew	%d0,-(%a0)
	btst	#13,%d0
	bne	1f
	moveq	#1,%d0
	movel	%d0,_m68k_user_mode
	bra	2f
1:	clrl	_m68k_user_mode
2:
	movel	0(%sp),%d0
	movel	%d0,-(%a0)
	movel	32(%sp),%d0
	movel	%d0,-(%a0)
	movel	%a0,%sp
	movel	(%sp),%a0
	movel	4(%sp),%d0
	addql	#8,%sp
	rte
	.endm

	.macro VECTOR_STUB n
m68k_vector_\n:
	SAVE_CONTEXT
	movel	%sp,-(%sp)
	movel	#\n,-(%sp)
	jsr	m68k_trap
	addql	#8,%sp
	RESTORE_CONTEXT
	.endm

	.macro VECTOR_ENTRY n
	.long	m68k_vector_\n
	.endm

	.text

	.set	vec, 2
	.rept	62
	VECTOR_STUB %vec
	.set	vec, vec + 1
	.endr

	.data
	.globl	m68k_vector_stubs
m68k_vector_stubs:
	.long	0, 0
	.set	vec, 2
	.rept	62
	VECTOR_ENTRY %vec
	.set	vec, vec + 1
	.endr

	.text

	.globl	_thread_user_exit
_thread_user_exit:
	moveq	#1,%d0
	trap	#0
1:	bra	1b

	.globl	_sched_intr
_sched_intr:
	tstl	sched_started
	beq	1f
	SAVE_CONTEXT
	jsr	sched_tick
	movel	%sp,-(%sp)
	jsr	sched_preempt
	addql	#4,%sp
	RESTORE_CONTEXT
1:
	rte

	.data
	.globl	_m68k_user_mode
_m68k_user_mode:
	.long	0

	.text

	.globl	_intr_save
_intr_save:
	clrl	%d0
	tstl	_m68k_user_mode
	bne	1f
	movew	%sr,%d0
	oriw	#0x0700,%sr
1:	rts

	.globl	_intr_restore
_intr_restore:
	movel	4(%sp),%d0
	btst	#13,%d0
	bne	1f
	rts
1:
	movew	%d0,%sr
	rts
