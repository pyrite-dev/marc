.section .text
.global _start

#ifdef __KERNEL__
.extern _data_load
.extern _data_start
.extern _data_end
.extern _bss_start
.extern _bss_end
.extern _kernel_stack
#else
.extern __heap_init
.extern _environ
.extern ___progname
#endif

#ifdef __KERNEL__
copy_data:
	lda _data_load, g0
	lda _data_start, g1
	lda _data_end, g2
1:
	cmpobge g1, g2, 1f

	ld (g0), g3
	st g3, (g1)

	addo 4, g0, g0
	addo 4, g1, g1
	b 1b
1:
	ret

clear_bss:
	lda _bss_start, g0
	lda _bss_end, g1
1:
	cmpobge g0, g1, 1f
	
	mov 0, g2
	st g2, (g0)

	addo 4, g0, g0
	b 1b
1:
	ret
#endif

_start:
#ifdef __KERNEL__
	mov 0, pfp
	lda _kernel_stack, fp
	lda _kernel_stack + 64, sp

	call copy_data
	call clear_bss

	call _kmain
1:
	b 1b
#else
	mov g0, r3
	mov g1, r4
	mov g2, r5
	call __heap_init
	mov r3, g0
	mov r4, g1
	mov r5, g2
	lda _environ, g6
	st g2, (g6)
	ld (g1), g6
	lda ___progname, g7
	st g6, (g7)

	call _main
	call __exit
1:
	b 1b
#endif

#ifndef __KERNEL__
.global ___main
___main:
	ret
#endif
