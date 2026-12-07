.section .text

.global multiboot_entry
multiboot_entry:
	jmp 1f			# skip over the header

	.align 4
multiboot_header:
	.long 0x1BADB002
	.long 0x00000003	# page-align modules, provide the memory map
	.long -(0x1BADB002 + 0x00000003)

1:
	cli	# just to be sure ...

	movl %eax, multiboot_magic
	movl %ebx, multiboot_info

	movl $_kernel_stack, %esp
	jmp _start

.section .data

.global multiboot_magic
.global multiboot_info

multiboot_magic:
	.long 0
multiboot_info:
	.long 0

.section .note.GNU-stack,"",@progbits
