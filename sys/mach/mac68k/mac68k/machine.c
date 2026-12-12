#include <sys/device.h>
#include <machine/mac_hw.h>
#include <machine/mac_machine.h>

#include <stddef.h>

struct mac68k_machine_info mac68k_machine;
int			   m68k_cpu;

static const struct mac68k_machine_info early_machine = {
    .name	= "Macintosh 128K/512K",
    .model	= MAC68K_MODEL_EARLY,
    .cpu	= M68K_CPU_68000,
    .adb	= 0,
    .nubus	= 0,
    .via_addr	= 0xefe1fe,
    .via_stride = 512,
    .via_irq	= 1,
    .via_speed	= 200,
    .via_clock	= 392000,
    .scc_addr	= 0x9ffff8,
    .scc_waddr	= 0xbffff9,
    .scc_irq	= 2,
    .scc_clock	= 3672000,
    .scc_baud	= 9600,
    .ncr_addr	= 0,
    .ncr_waddr	= 0,
    .ncr_stride = 0,
    .iwm_addr	= 0xdfe1ff,
    .iwm_stride = 512,
};

static const struct mac68k_machine_info plus_machine = {
    .name	= "Macintosh Plus/512Ke",
    .model	= MAC68K_MODEL_PLUS,
    .cpu	= M68K_CPU_68000,
    .adb	= 0,
    .nubus	= 0,
    .via_addr	= 0xefe1fe,
    .via_stride = 512,
    .via_irq	= 1,
    .via_speed	= 200,
    .via_clock	= 392000,
    .scc_addr	= 0x9ffff8,
    .scc_waddr	= 0xbffff9,
    .scc_irq	= 2,
    .scc_clock	= 3672000,
    .scc_baud	= 9600,
    .ncr_addr	= 0x580000,
    .ncr_waddr	= 0x580001,
    .ncr_stride = 16,
    .iwm_addr	= 0xdfe1ff,
    .iwm_stride = 512,
};

static const struct mac68k_machine_info se_machine = {
    .name	= "Macintosh SE",
    .model	= MAC68K_MODEL_SE,
    .cpu	= M68K_CPU_68000,
    .adb	= 1,
    .nubus	= 0,
    .via_addr	= 0xefe1fe,
    .via_stride = 512,
    .via_irq	= 1,
    .via_speed	= 200,
    .via_clock	= 392000,
    .scc_addr	= 0x9ffff8,
    .scc_waddr	= 0xbffff9,
    .scc_irq	= 2,
    .scc_clock	= 3672000,
    .scc_baud	= 9600,
    .ncr_addr	= 0x580000,
    .ncr_waddr	= 0x580001,
    .ncr_stride = 16,
    .iwm_addr	= 0xdfe1ff,
    .iwm_stride = 512,
};

static const struct mac68k_machine_info ii_machine = {
    .name	= "Macintosh II",
    .model	= MAC68K_MODEL_II,
    .cpu	= M68K_CPU_68020,
    .adb	= 1,
    .nubus	= 1,
    .via_addr	= 0x50f00000,
    .via_stride = 512,
    .via_irq	= 1,
    .via_speed	= 200,
    .via_clock	= 783360,
    .scc_addr	= 0x50f04000,
    .scc_waddr	= 0x50f04000,
    .scc_irq	= 4,
    .scc_clock	= 3686400,
    .scc_baud	= 9600,
    .ncr_addr	= 0x50f10000,
    .ncr_waddr	= 0x50f10000,
    .ncr_stride = 16,
    .iwm_addr	= 0x50f16000,
    .iwm_stride = 512,
};

static const struct mac68k_machine_info unsupported_machine = {
    .name  = "Unsupported Macintosh",
    .model = MAC68K_MODEL_UNSUPPORTED,
    .cpu   = M68K_CPU_68020,
};

void mac68k_identify(void) {
	unsigned int			  rombase = MAC_ROMBASE;
	unsigned char			  romver  = *(volatile unsigned char*)(rombase + 9);
	const struct mac68k_machine_info* model;

	/*
	 * The ROM version byte at ROMBase+9 identifies the machine family.
	 * Early 64K ROMs are 0x69 and below; the Plus uses 0x75, the SE 0x76,
	 * and the Mac II 0x78. The later 0x7c ROMs cover the LC/Quadra family.
	 */
	if(romver <= 0x69) {
		model = &early_machine;
	} else if(romver == 0x75) {
		model = &plus_machine;
	} else if(romver == 0x76) {
		model = &se_machine;
	} else if(romver == 0x78) {
		model = &ii_machine;
	} else {
		model = &unsupported_machine;
	}

	mac68k_machine = *model;
	m68k_cpu       = model->cpu; /* FIXME: we probably shouldn't determine the cpu by the mac model */
}
