ENTRY(multiboot_entry)

SECTIONS {
	. = 0x100000;

	.text : {
		*(.text);
		*(.rodata);
	}

	.data : {
		. = ALIGN(4);
		_data_start = .;
		*(.data);
		. = ALIGN(4);
		_data_end = .;
	}

	.bss (NOLOAD) : {
		. = ALIGN(4);
		_bss_start = .;
		*(.bss);
		*(COMMON);
		_bss_end = .;
	}

	.bss (NOLOAD) : {
		. = ALIGN(4);
		. += 4096;
		_kernel_stack = .;
	}

	/DISCARD/ : {
		*(.stab);
		*(.comment);
		*(.stabstr);
	}
}
