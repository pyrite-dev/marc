ENTRY(_start)

SECTIONS {
	.text : {
		*(.text .text.*)
		*(.rodata .rodata.* .rodata.str1.*)
	}

	. = ALIGN(4);

	.data : {
		*(.data .data.*)
	}

	. = ALIGN(4);

	.bss (NOLOAD) : {
		*(.bss .bss.*)
		*(COMMON)
	}

	/DISCARD/ : {
		*(.eh_frame .eh_frame.*)
		*(.comment .note*)
		*(.stab .stabstr)
	}
}
