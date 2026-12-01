#include <sys/machdep.h>
#include <sys/kmem.h>

#include <stddef.h>

#include <machine/bootinfo.h>
#include <machine/mac_hw.h>

#include "../../../dev/via.h"

extern char _end;

/* set by _start from the arguments that the boot block passes in */
unsigned int boot_screen_width;
unsigned int boot_screen_height;
const char*  boot_cmdline;
char	     boot_args[BOOT_ARGS_MAX];

void machdep_init(void) {
	int i;

	for(i = 0; boot_cmdline != NULL && i < BOOT_ARGS_MAX - 1 && boot_cmdline[i] != 0; i++) {
		boot_args[i] = boot_cmdline[i];
	}
	boot_args[i] = 0;

#if defined(__mc68020__) || defined(__mc68030__) || defined(__mc68040__) || defined(__mc68060__)
	/* clear both Mac II VIAs until a driver asks for them */
	MACII_VIA1(VIA_IER) = 0x7f;
	MACII_VIA1(VIA_IFR) = 0xff;
	MACII_VIA2(VIA_IER) = 0x7f;
	MACII_VIA2(VIA_IFR) = 0xff;
#else
	MAC_VIA(VIA_IER) = 0x7f; /* disable all VIA interrupts until a driver asks for them */
	MAC_VIA(VIA_IFR) = 0x7f; /* and clear anything that is already pending */
#endif
	kmem_init(&_end, (void*)(MAC_MEMTOP - MAC_VIDEO_RESERVE));
}
