#include <sys/machdep.h>
#include <sys/kmem.h>
#include <sys/interrupt.h>

#include <stddef.h>

#include <machine/bootinfo.h>
#include <machine/mac_hw.h>
#include <machine/mac_machine.h>
#include <machine/pmap.h>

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

	mac68k_identify();

	if(mac68k_machine.via_addr != 0) {
		volatile unsigned char* via = (volatile unsigned char*)mac68k_machine.via_addr;

		via[512 * VIA_IER] = 0x7f; /* disable all VIA interrupts until a driver asks for them */
		via[512 * VIA_IFR] = 0x7f; /* and clear anything that is already pending */

		if(mac68k_machine.model == MAC68K_MODEL_QUADRA800 ||
		   mac68k_machine.model == MAC68K_MODEL_LC475) {
			via[512 * VIA_DDRB] |= 0x40;
			via[512 * VIA_ORB] |= 0x40;
		} else if(mac68k_machine.via_irq == 6) {
			via[512 * VIA_DDRB] |= 0x40;
			via[512 * VIA_ORB] &= ~0x40;
		}
	}

	if(mac68k_machine.via2_type == MAC68K_VIA2_VIA) {
		volatile unsigned char* via2 = (volatile unsigned char*)mac68k_machine.via2_addr;

		via2[mac68k_machine.via2_stride * VIA_IER] = 0x7f;
		via2[mac68k_machine.via2_stride * VIA_IFR] = 0xff;
	} else if(mac68k_machine.via2_type == MAC68K_VIA2_RBV) {
		volatile unsigned char* rbv = (volatile unsigned char*)mac68k_machine.via2_addr;

		rbv[0x13] = 0x7f;
		rbv[0x03] = 0xff;
	}

	if(mac68k_machine.model == MAC68K_MODEL_QUADRA700 ||
	   mac68k_machine.model == MAC68K_MODEL_QUADRA800 ||
	   mac68k_machine.model == MAC68K_MODEL_LC475 ||
	   mac68k_machine.model == MAC68K_MODEL_QUADRA900 ||
	   mac68k_machine.model == MAC68K_MODEL_QUADRA950) {
		volatile unsigned char* asc = (volatile unsigned char*)0x50f14000;

		asc[0x01] = 0;
		(void)asc[0x804];
	}

	kmem_init(&_end, (void*)(MAC_MEMTOP - MAC_VIDEO_RESERVE));

	if(m68k_cpu == M68K_CPU_68020 || m68k_cpu == M68K_CPU_68030 ||
	   m68k_cpu == M68K_CPU_68040) {
		unsigned short sr;
		unsigned int   rombase = MAC_ROMBASE;

		__asm__ __volatile__("movew %%sr,%0" : "=d"(sr));

		/* exception vectors are needed to probe for the PMMU */
		intr_init();

		pmap_bootstrap();

		if(pmap_mmu_present()) {
			int error;
			error = pmap_map_kernel(0, (size_t)MAC_MEMTOP);
			error |= pmap_map_kernel(rombase, 0x100000);

			if(mac68k_machine.via_addr != 0)
				error |= pmap_map_kernel((unsigned int)mac68k_machine.via_addr & ~0xfffffU, 0x100000);

			/* Map the display aperture selected by the machine profile. */
			error |= pmap_map_kernel((unsigned int)mac68k_framebuffer_address() & 0xff000000U, 0x1000000U);

			if(error == 0) pmap_start();
		}

		__asm__ __volatile__("movew %0,%%sr" ::"d"(sr));
	}
}
