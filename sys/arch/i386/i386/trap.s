.extern i386_trap
.extern i386_double_fault
.extern sched_started
.extern sched_tick
.extern sched_preempt
.extern i386_intr_signal_deliver
.extern syscall_dispatch
.extern thread_current
.extern thread_exit
.extern ticks

# struct iregs offsets
.set IREGS_EIP, 0
.set IREGS_CS, 4
.set IREGS_EFLAGS, 8
.set IREGS_ESP, 12
.set IREGS_USP, 16
.set IREGS_SS, 20
.set IREGS_KTOP, 24
.set IREGS_DS, 60
.set IREGS_ES, 64
.set IREGS_FS, 68
.set IREGS_GS, 72
.set IREGS_SIZE, 76

# struct thread offsets
.set THREAD_KSTACK_BASE, 128
.set THREAD_KSTACK_SIZE, 132

.section .text

.macro TRAP_SAVE
	cld
	pushl %gs
	pushl %fs
	pushl %es
	pushl %ds
	pushal
	subl $28, %esp

	movw $0x10, %ax
	movw %ax, %ds
	movw %ax, %es

	# %ecx = 4 for vectors with a hardware error code, else 0
	movl 76(%esp), %eax
	xorl %ecx, %ecx
	cmpl $8, %eax
	je 90f
	cmpl $10, %eax
	je 90f
	cmpl $11, %eax
	je 90f
	cmpl $12, %eax
	je 90f
	cmpl $13, %eax
	je 90f
	cmpl $14, %eax
	je 90f
	cmpl $17, %eax
	je 90f
	cmpl $21, %eax
	je 90f
	cmpl $29, %eax
	je 90f
	cmpl $30, %eax
	jne 91f
90:
	movl $4, %ecx
91:
	movl $0, 40(%esp)	# oesp slot: hardware error code, 0 if none
	cmpl $4, %ecx
	jne 97f
	movl 80(%esp), %eax
	movl %eax, 40(%esp)
97:
	movl 80(%esp,%ecx), %eax	# eip
	movl %eax, IREGS_EIP(%esp)
	movl 84(%esp,%ecx), %eax	# cs
	movl %eax, IREGS_CS(%esp)
	movl 88(%esp,%ecx), %eax	# eflags
	movl %eax, IREGS_EFLAGS(%esp)

	testl $0x20000, IREGS_EFLAGS(%esp)
	je 96f
	# VM86: CPU nulled ds/es/fs/gs; real values are in the hardware frame
	movl 100(%esp,%ecx), %eax	# es
	movl %eax, IREGS_ES(%esp)
	movl 104(%esp,%ecx), %eax	# ds
	movl %eax, IREGS_DS(%esp)
	movl 108(%esp,%ecx), %eax	# fs
	movl %eax, IREGS_FS(%esp)
	movl 112(%esp,%ecx), %eax	# gs
	movl %eax, IREGS_GS(%esp)
96:
	testl $3, IREGS_CS(%esp)
	jne 92f
	testl $0x20000, IREGS_EFLAGS(%esp)
	jne 92f

	# ring 0 ...
	leal 92(%esp,%ecx), %eax
	movl %eax, IREGS_ESP(%esp)
	movl %eax, IREGS_USP(%esp)
	movl $16, IREGS_SS(%esp)	# I386_SEG_KDATA
	jmp 93f
92:
	# ring 3 / VM86 ...
	movl 92(%esp,%ecx), %eax
	movl %eax, IREGS_USP(%esp)
	movl 96(%esp,%ecx), %eax
	movl %eax, IREGS_SS(%esp)
	leal 100(%esp,%ecx), %eax
	movl %eax, IREGS_ESP(%esp)
93:
	movl 76(%esp), %ebx		# keep the vector in ebx

	movl $0, i386_user_mode

	movl $_int_stack + 16384, IREGS_KTOP(%esp)

	call thread_current
	testl %eax, %eax
	je 94f
	movl THREAD_KSTACK_BASE(%eax), %ecx
	testl %ecx, %ecx
	je 94f
	addl THREAD_KSTACK_SIZE(%eax), %ecx
	movl %ecx, IREGS_KTOP(%esp)

	testl $3, IREGS_CS(%esp)
	jne 95f
	testl $0x20000, IREGS_EFLAGS(%esp)
	je 94f
95:
	# ring 3 / VM86...
	movl %ecx, %edx
	leal -IREGS_SIZE(%ecx), %edi
	movl %esp, %esi
	movl $(IREGS_SIZE / 4), %ecx
	cld
	rep movsl
	leal -IREGS_SIZE(%edx), %esp
	movl %edx, IREGS_ESP(%esp)
94:
.endm

i386_trap_entry:
	TRAP_SAVE

	pushl %esp
	pushl %ebx
	call i386_trap
	addl $8, %esp

	jmp i386_trap_restore

.global _syscall_entry
_syscall_entry:
	pushl $128
	TRAP_SAVE

	sti

	pushl %esp
	call syscall_dispatch
	addl $4, %esp

	# a wakeup during the syscall switches before returning to user;
	# cli so other things do not destroy this stack
	cli
	cmpl $0, sched_started
	je 1f
	pushl %esp
	call sched_preempt
	addl $4, %esp
1:

	jmp i386_trap_restore

.global _sched_yield_entry
_sched_yield_entry:
	pushl $129
	TRAP_SAVE

	cmpl $0, sched_started
	je 1f
	pushl %esp
	call sched_preempt
	addl $4, %esp
1:
	jmp i386_trap_restore

.global _sched_intr
_sched_intr:
	pushl $0
	TRAP_SAVE

	cmpl $0, sched_started
	je 1f

	call sched_tick

	pushl %esp
	call sched_preempt
	addl $4, %esp
1:

	movb $0x20, %al
	outb %al, $0x20

	cmpl $0, sched_started
	je 2f

	pushl %esp
	call i386_intr_signal_deliver
	addl $4, %esp
2:

	jmp i386_trap_restore

i386_trap_restore:
	cli			# frame restore + iret must not be preempted
	movl %esp, %esi
	subl $IREGS_SIZE, %esp
	movl %esp, %edi
	movl $(IREGS_SIZE / 4), %ecx
	cld
	rep movsl

	andl $0xffffbfff, IREGS_EFLAGS(%esp)	# clear NT: iret must not task-switch

	movl IREGS_ESP(%esp), %edi
	testl $0x20000, IREGS_EFLAGS(%esp)
	je 7f
	subl $76, %edi			# VM86 frame includes es/ds/fs/gs
	jmp 2f
7:
	testl $3, IREGS_CS(%esp)
	je 1f
	subl $60, %edi
	jmp 2f
1:
	subl $52, %edi
2:
	movl 28(%esp), %eax		# edi
	movl %eax, 0(%edi)
	movl 32(%esp), %eax		# esi
	movl %eax, 4(%edi)
	movl 36(%esp), %eax		# ebp
	movl %eax, 8(%edi)
	movl 44(%esp), %eax		# ebx
	movl %eax, 16(%edi)
	movl 48(%esp), %eax		# edx
	movl %eax, 20(%edi)
	movl 52(%esp), %eax		# ecx
	movl %eax, 24(%edi)
	movl 56(%esp), %eax		# eax
	movl %eax, 28(%edi)
	movl IREGS_EIP(%esp), %eax
	movl %eax, 40(%edi)
	movl IREGS_CS(%esp), %eax
	movl %eax, 44(%edi)
	movl IREGS_EFLAGS(%esp), %eax
	movl %eax, 48(%edi)
	testl $3, IREGS_CS(%esp)
	jne 8f
	testl $0x20000, IREGS_EFLAGS(%esp)
	je 3f
8:
	movl IREGS_USP(%esp), %eax
	movl %eax, 52(%edi)
	movl IREGS_SS(%esp), %eax
	movl %eax, 56(%edi)
	testl $0x20000, IREGS_EFLAGS(%esp)
	je 3f
	movl IREGS_ES(%esp), %eax
	movl %eax, 60(%edi)
	movl IREGS_DS(%esp), %eax
	movl %eax, 64(%edi)
	movl IREGS_FS(%esp), %eax
	movl %eax, 68(%edi)
	movl IREGS_GS(%esp), %eax
	movl %eax, 72(%edi)
3:
	movl IREGS_CS(%esp), %eax
	andl $3, %eax
	testl %eax, %eax
	jne 9f
	testl $0x20000, IREGS_EFLAGS(%esp)
	je 10f
9:
	movl $1, %eax
	jmp 11f
10:
	xorl %eax, %eax
11:
	movl %eax, i386_user_mode

	testl $0x20000, IREGS_EFLAGS(%esp)
	jne 12f			# VM86 selectors load via iret frame only
	movl IREGS_DS(%esp), %eax
	movl %eax, %ds
	movl IREGS_ES(%esp), %eax
	movl %eax, %es
	movl IREGS_FS(%esp), %eax
	movl %eax, %fs
	movl IREGS_GS(%esp), %eax
	movl %eax, %gs
12:
	movl %edi, %esp
	popal
	addl $8, %esp			# skip ds/es
	iret

.global _double_fault_entry
_double_fault_entry:
	cli
	cld
	movw $0x10, %ax
	movw %ax, %ds
	movw %ax, %es
	call i386_double_fault
1:
	hlt
	jmp 1b

.global _thread_kernel_exit
_thread_kernel_exit:
	call thread_exit
1:
	jmp 1b

.altmacro

.macro IDT_STUB n
i386_stub_\n:
	pushl $\n
	jmp i386_trap_entry
.endm

.macro IDT_ENTRY n
	.long i386_stub_\n
.endm

.set vec, 0
.rept 256
IDT_STUB %vec
.set vec, vec + 1
.endr

.section .data

.global i386_idt_stubs
i386_idt_stubs:
.set vec, 0
.rept 256
IDT_ENTRY %vec
.set vec, vec + 1
.endr

.global i386_user_mode
i386_user_mode:
	.long 0

.section .text

.global _thread_user_exit
_thread_user_exit:
	movl $1, %eax		# SYS_exit
	movl $0, %ebx
	int $0x80
1:
	jmp 1b

.global _intr_save
.global _intr_restore

_intr_save:
	movl i386_user_mode, %eax
	testl %eax, %eax
	jne 1f
	pushfl
	cli
	popl %eax
	ret
1:
	xorl %eax, %eax
	ret

_intr_restore:
	movl i386_user_mode, %eax
	testl %eax, %eax
	jne 1f
	pushl 4(%esp)
	popfl
1:
	ret

.section .bss
.global _int_stack
.align 4
_int_stack:
	.space 16384

.section .note.GNU-stack,"",@progbits
