SECTIONS {
	.text : {
		*(.text .text.*)
		*(.rodata .rodata.* .rodata.str1.*)
	}

	.data : {
		*(.data .data.*)
	}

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
