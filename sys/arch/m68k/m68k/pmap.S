	.text

	.globl	_m68k_pmmu_probe
_m68k_pmmu_probe:
	subql	#4,%sp
	movel	#0,%sp@			/* TC scratch */
	clrl	m68k_probe_faulted
	lea	1f,%a1
	movel	%a1,m68k_probe_recover_pc
	lea	%sp@,%a0
	.word	0xf010			/* pmove %tc,%a0@ */
	.word	0x4200
	moveq	#1,%d0
	bra	2f
1:	moveq	#0,%d0
2:	clrl	m68k_probe_recover_pc
	addql	#4,%sp
	rts
