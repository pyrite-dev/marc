	.text

#ifdef __KERNEL__
/* copies .data from its load address to the address it was linked at */
copy_data:
	lea	_data_load,%a0
	lea	_data_start,%a1
	lea	_data_end,%a2

	cmpal	%a1,%a0
	beq	2f /* already in place, nothing to copy */

1:	cmpal	%a2,%a1
	bcc	2f
	movel	(%a0)+,(%a1)+
	bra	1b
2:	rts

/* clears .bss */
clear_bss:
	lea	_bss_start,%a0
	lea	_bss_end,%a1

1:	cmpal	%a1,%a0
	bcc	2f
	clrl	(%a0)+
	bra	1b
2:	rts
#endif

	.globl	_start
_start:
#ifdef __KERNEL__
	movew	#0x2700,%sr

	/* the bootloader's stack is not used past this point, save the arguments */
	movel	4(%sp),%d3
	movel	8(%sp),%d4
	movel	12(%sp),%d5

#ifdef __mc68020__
	/*
	 * The ROM may leave the 68030/68040 MMU enabled. The kernel starts
	 * at its physical load address, so disable translation before setup.
	 */
	moveq	#0,%d0
	movec	%d0,%cacr
	movel	#0x200,%d0
	movec	%d0,%cacr
	movec	%cacr,%d0
	tstl	%d0
	jeq	1f

	movel	#0x0808,%d0
	movec	%d0,%cacr
	clrl	-(%sp)
	.long	0xf0174000
	addql	#4,%sp
	jra	3f

1:
	bset	#31,%d0
	movec	%d0,%cacr
	movec	%cacr,%d0
	btst	#31,%d0
	jeq	3f

	moveq	#0,%d0
	movec	%d0,%cacr
	.word	0xf4f8
	moveq	#0,%d0
	.long	0x4e7b0003
	.long	0x4e7b0004
	.long	0x4e7b0005
	.long	0x4e7b0006
	.long	0x4e7b0007
	.word	0xf518
3:
#endif

	lea	_kernel_stack_top,%sp

	jsr	copy_data
	jsr	clear_bss

	movel	%d3,boot_screen_width
	movel	%d4,boot_screen_height
	movel	%d5,boot_cmdline

	jsr	kmain
1:	bra	1b
#else
	jsr _heap_init

	movel	12(%sp),%d0
	movel	%d0,environ

	movel	12(%sp),-(%sp)	/* envp */
	movel	12(%sp),-(%sp)	/* argv */
	movel	12(%sp),-(%sp)	/* argc */
	jsr	main
	lea	12(%sp),%sp

	movel	%d0,%sp@-	/* exit status */
	jsr	exit
	addql	#4,%sp
1:	bra	1b
#endif
