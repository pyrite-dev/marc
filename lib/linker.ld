SECTIONS {
	.text : {
		*(.text);
		*(.rodata);
	}

	.data : {
		*(.data);
	}

	.bss (NOLOAD) : {
		*(.bss);
		*(COMMON);
	}

	/DISCARD/ : {
		*(.stab);
		*(.comment);
		*(.stabstr);
	}
}
