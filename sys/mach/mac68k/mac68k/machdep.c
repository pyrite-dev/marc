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

	if(mac68k_machine.model == MAC68K_MODEL_II) {
		volatile unsigned char* via1 = (volatile unsigned char*)mac68k_machine.via_addr;
		volatile unsigned char* via2 = via1 + 0x2000;

		via1[512 * VIA_IER] = 0x7f;
		via1[512 * VIA_IFR] = 0xff;
		via2[512 * VIA_IER] = 0x7f;
		via2[512 * VIA_IFR] = 0xff;
	} else if(mac68k_machine.via_addr != 0) {
		volatile unsigned char* via = (volatile unsigned char*)mac68k_machine.via_addr;

		via[512 * VIA_IER] = 0x7f; /* disable all VIA interrupts until a driver asks for them */
		via[512 * VIA_IFR] = 0x7f; /* and clear anything that is already pending */
	}

	kmem_init(&_end, (void*)(MAC_MEMTOP - MAC_VIDEO_RESERVE));

	if(m68k_cpu == M68K_CPU_68020) {
		unsigned short sr;
		unsigned int   rombase = MAC_ROMBASE;

		__asm__ __volatile__("movew %%sr,%0" : "=d"(sr));

		/* exception vectors are needed to probe for the PMMU */
		intr_init();

		pmap_bootstrap();

		if(mac68k_machine.model == MAC68K_MODEL_II && m68k_cpu == M68K_CPU_68030) {
			mac68k_machine.cpu  = M68K_CPU_68030;
			mac68k_machine.name = ((unsigned int)MAC_SCRNBASE >> 28) == 0xE ? "Macintosh SE/30" : "Macintosh IIx/IIcx";
		}

		if(pmap_mmu_present()) {
			int error = 0;

			error |= pmap_map_kernel(0, (size_t)MAC_MEMTOP);
			error |= pmap_map_kernel(rombase, 0x100000);

			if(mac68k_machine.via_addr != 0)
				error |= pmap_map_kernel((unsigned int)mac68k_machine.via_addr & ~0xfffffU, 0x100000);

			/* NuBus super slot: map the slot holding the display, the
			   whole 256MB range would overflow a 32-bit end address */
			error |= pmap_map_kernel((unsigned int)MAC_SCRNBASE & 0xff000000U, 0x1000000U);

			if(error == 0) pmap_start();
		}

		__asm__ __volatile__("movew %0,%%sr" ::"d"(sr));
	}
}
