	.text

	.globl	_m68k_mmu_probe
_m68k_mmu_probe:
	lea	%sp@(-16),%sp
	clrl	m68k_probe_faulted
	lea	9f,%a1
	movel	%a1,m68k_probe_recover_pc
	lea	%sp@,%a0
	.word	0xf010			/* pmove %tc,%a0@ */
	.word	0x4200
	movel	%sp@,m68k_probe_tc
	bra	1f
9:	moveq	#0,%d0
	bra	8f
1:
	movel	#0xa5a5a5a5,%sp@(4)
	movel	#0xa5a5a5a5,%sp@(8)
	lea	10f,%a1
	movel	%a1,m68k_probe_recover_pc
	lea	%sp@(4),%a0
	.word	0xf010			/* pmove %tt0,%a0@ */
	.word	0x0a00
	cmpl	#0xa5a5a5a5,%sp@(8)
	bne	2f
	moveq	#2,%d0
	bra	8f
2:	moveq	#1,%d0
	bra	8f
10:	moveq	#1,%d0
8:	clrl	m68k_probe_recover_pc
	lea	%sp@(16),%sp
	rts
