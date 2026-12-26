#include <sys/device.h>
#include <machine/mac_hw.h>
#include <machine/mac_machine.h>

#include <stddef.h>

struct mac68k_machine_info mac68k_machine;
int			   m68k_cpu;

#define MAC68K_IO_BASE	  0x50f00000
#define MAC68K_VIDEO_BASE 0xf9000000

static const struct mac68k_machine_info early_machine = {
    .name	= "Macintosh 128K/512K",
    .model	= MAC68K_MODEL_EARLY,
    .cpu	= M68K_CPU_68000,
    .adb	= MAC68K_ADB_MACKBD,
    .nubus	= 0,
    .via_addr	= 0xefe1fe,
    .via_stride = 512,
    .via_irq	= 1,
    .via_speed	= 200,
    .via_clock	= 392000,
    .via2_type	= MAC68K_VIA2_NONE,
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
    .adb	= MAC68K_ADB_MACKBD,
    .nubus	= 0,
    .via_addr	= 0xefe1fe,
    .via_stride = 512,
    .via_irq	= 1,
    .via_speed	= 200,
    .via_clock	= 392000,
    .via2_type	= MAC68K_VIA2_NONE,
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
    .adb	= MAC68K_ADB_DIRECT,
    .nubus	= 0,
    .via_addr	= 0xefe1fe,
    .via_stride = 512,
    .via_irq	= 1,
    .via_speed	= 200,
    .via_clock	= 392000,
    .via2_type	= MAC68K_VIA2_NONE,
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
    .name	 = "Macintosh II",
    .model	 = MAC68K_MODEL_II,
    .cpu	 = M68K_CPU_68020,
    .adb	 = MAC68K_ADB_DIRECT,
    .nubus	 = 1,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 1,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_VIA,
    .via2_addr	 = MAC68K_IO_BASE + 0x2000,
    .via2_stride = 512,
    .via2_irq	 = 2,
    .scc_addr	 = 0x50f04000,
    .scc_waddr	 = 0x50f04000,
    .scc_irq	 = 4,
    .scc_clock	 = 3686400,
    .scc_baud	 = 9600,
    .ncr_addr	 = 0x50f10000,
    .ncr_waddr	 = 0x50f10000,
    .ncr_stride	 = 16,
    .iwm_addr	 = 0x50f16000,
    .iwm_stride	 = 512,
};

static const struct mac68k_machine_info lc_machine = {
    .name	 = "Macintosh LC",
    .model	 = MAC68K_MODEL_LC,
    .cpu	 = M68K_CPU_68020,
    .adb	 = MAC68K_ADB_EGRET,
    .video_bpp	 = 1,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 1,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_RBV,
    .via2_addr	 = 0x50f26000,
    .via2_stride = 1,
    .via2_irq	 = 2,
    .scc_addr	 = 0x50f04000,
    .scc_waddr	 = 0x50f04000,
    .scc_irq	 = 4,
    .scc_clock	 = 7833600,
    .scc_baud	 = 9600,
    .ncr_addr	 = 0x50f10000,
    .ncr_waddr	 = 0x50f12000,
    .ncr_stride	 = 16,
    .iwm_addr	 = 0x50f16000,
    .iwm_stride	 = 512,
};

static const struct mac68k_machine_info lcii_machine = {
    .name	 = "Macintosh LC II",
    .model	 = MAC68K_MODEL_LCII,
    .cpu	 = M68K_CPU_68030,
    .adb	 = MAC68K_ADB_EGRET,
    .video_bpp	 = 1,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 1,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_RBV,
    .via2_addr	 = 0x50f26000,
    .via2_stride = 1,
    .via2_irq	 = 2,
    .scc_addr	 = 0x50f04000,
    .scc_waddr	 = 0x50f04000,
    .scc_irq	 = 4,
    .scc_clock	 = 7833600,
    .scc_baud	 = 9600,
    .ncr_addr	 = 0x50f10000,
    .ncr_waddr	 = 0x50f12000,
    .ncr_stride	 = 16,
    .iwm_addr	 = 0x50f16000,
    .iwm_stride	 = 512,
};

static const struct mac68k_machine_info lciii_machine = {
    .name	 = "Macintosh LC III",
    .model	 = MAC68K_MODEL_LCIII,
    .cpu	 = M68K_CPU_68030,
    .adb	 = MAC68K_ADB_EGRET,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 1,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_RBV,
    .via2_addr	 = 0x50f26000,
    .via2_stride = 1,
    .via2_irq	 = 2,
    .scc_addr	 = 0x50f04000,
    .scc_waddr	 = 0x50f04000,
    .scc_irq	 = 4,
    .scc_clock	 = 7833600,
    .scc_baud	 = 9600,
    .ncr_addr	 = 0x50f10000,
    .ncr_waddr	 = 0x50f12000,
    .ncr_stride	 = 16,
    .iwm_addr	 = 0x50f16000,
    .iwm_stride	 = 512,
};

static const struct mac68k_machine_info q700_machine = {
    .name	 = "Macintosh Quadra 700",
    .model	 = MAC68K_MODEL_QUADRA700,
    .cpu	 = M68K_CPU_68040,
    .adb	 = MAC68K_ADB_DIRECT,
    .nubus	 = 1,
    .video_bpp	 = 8,
    .video_base	 = MAC68K_VIDEO_BASE,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 6,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_VIA,
    .via2_addr	 = MAC68K_IO_BASE + 0x2000,
    .via2_stride = 512,
    .via2_irq	 = 2,
    .scc_addr	 = 0x50f0c000,
    .scc_waddr	 = 0x50f0c000,
    .scc_irq	 = 4,
    .scc_clock	 = 7833600,
    .scc_baud	 = 9600,
    .esp_addr	 = 0x50f0f000,
    .esp_pdma	 = 0x50f0f100,
    .iwm_addr	 = 0x50f1e000,
    .iwm_stride	 = 512,
};

static const struct mac68k_machine_info q800_machine = {
    .name	 = "Macintosh Quadra 800",
    .model	 = MAC68K_MODEL_QUADRA800,
    .cpu	 = M68K_CPU_68040,
    .adb	 = MAC68K_ADB_DIRECT,
    .nubus	 = 1,
    .video_bpp	 = 8,
    .video_base	 = MAC68K_VIDEO_BASE,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 1,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_VIA,
    .via2_addr	 = MAC68K_IO_BASE + 0x2000,
    .via2_stride = 512,
    .via2_irq	 = 2,
    .scc_addr	 = 0x50f0c000,
    .scc_waddr	 = 0x50f0c000,
    .scc_irq	 = 4,
    .scc_clock	 = 7833600,
    .scc_baud	 = 9600,
    .esp_addr	 = 0x50f10000,
    .esp_pdma	 = 0x50f10100,
    .iwm_addr	 = 0x50f1e000,
    .iwm_stride	 = 512,
};

static const struct mac68k_machine_info lc475_machine = {
    .name	 = "Macintosh LC 475/Quadra 605",
    .model	 = MAC68K_MODEL_LC475,
    .cpu	 = M68K_CPU_68040,
    .adb	 = MAC68K_ADB_CUDA,
    .video_bpp	 = 8,
    .video_base	 = MAC68K_VIDEO_BASE,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 1,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_VIA,
    .via2_addr	 = MAC68K_IO_BASE + 0x2000,
    .via2_stride = 512,
    .via2_irq	 = 2,
    .scc_addr	 = 0x50f0c000,
    .scc_waddr	 = 0x50f0c000,
    .scc_irq	 = 4,
    .scc_clock	 = 7833600,
    .scc_baud	 = 9600,
    .esp_addr	 = 0x50f10000,
    .esp_pdma	 = 0x50f10100,
    .iwm_addr	 = 0x50f1e000,
    .iwm_stride	 = 512,
};

static const struct mac68k_machine_info q900_machine = {
    .name	 = "Macintosh Quadra 900",
    .model	 = MAC68K_MODEL_QUADRA900,
    .cpu	 = M68K_CPU_68040,
    .adb	 = MAC68K_ADB_NONE,
    .nubus	 = 1,
    .video_bpp	 = 8,
    .video_base	 = MAC68K_VIDEO_BASE,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 6,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_VIA,
    .via2_addr	 = MAC68K_IO_BASE + 0x2000,
    .via2_stride = 512,
    .via2_irq	 = 2,
    .esp_addr	 = 0x50f0f000,
    .esp_pdma	 = 0x50f0f100,
};

static const struct mac68k_machine_info q950_machine = {
    .name	 = "Macintosh Quadra 950",
    .model	 = MAC68K_MODEL_QUADRA950,
    .cpu	 = M68K_CPU_68040,
    .adb	 = MAC68K_ADB_NONE,
    .nubus	 = 1,
    .video_bpp	 = 8,
    .video_base	 = MAC68K_VIDEO_BASE,
    .via_addr	 = MAC68K_IO_BASE,
    .via_stride	 = 512,
    .via_irq	 = 6,
    .via_speed	 = 200,
    .via_clock	 = 783360,
    .via2_type	 = MAC68K_VIA2_VIA,
    .via2_addr	 = MAC68K_IO_BASE + 0x2000,
    .via2_stride = 512,
    .via2_irq	 = 2,
    .esp_addr	 = 0x50f0f000,
    .esp_pdma	 = 0x50f0f100,
};

static const struct mac68k_machine_info unsupported_machine = {
    .name  = "Unsupported Macintosh",
    .model = MAC68K_MODEL_UNSUPPORTED,
    .cpu   = M68K_CPU_68020,
};

static unsigned char mac68k_via_cpuid(void) {
	volatile unsigned char* via = (volatile unsigned char*)MAC68K_IO_BASE;

	return via[512 * 15] & 0x56;
}

paddr_t mac68k_framebuffer_address(void) {
	paddr_t screen = MAC_SCRNBASE;

	if(mac68k_machine.video_base != 0 &&
	   (screen & 0xff000000U) != (mac68k_machine.video_base & 0xff000000U))
		screen = mac68k_machine.video_base + (screen & 0x000fffffU);

	return screen;
}

void mac68k_identify(void) {
	unsigned int			  rombase = MAC_ROMBASE;
	unsigned char			  romver  = *(volatile unsigned char*)(rombase + 9);
	const struct mac68k_machine_info* model;

	/*
	 * The ROM version byte at ROMBase+9 identifies the machine family.
	 * Early 64K ROMs are 0x69 and below; the Plus uses 0x75, the SE 0x76,
	 * and the Mac II 0x78. The 0x7c ROMs cover the LC/Quadra family.
	 */
	if(romver <= 0x69) {
		model = &early_machine;
	} else if(romver == 0x75) {
		model = &plus_machine;
	} else if(romver == 0x76) {
		model = &se_machine;
	} else if(romver == 0x78) {
		model = &ii_machine;
	} else if(romver == 0x7c) {
		unsigned char cpuid = mac68k_via_cpuid();

		switch(cpuid) {
		case 0x54:
			model = *(volatile unsigned int*)rombase == 0x35c28f5f ? &lcii_machine : &lc_machine;
			break;
		case 0x00:
		{
			unsigned int id = *(volatile unsigned int*)0x5ffffffc;

			model = (id == 0xa55a0001 || id == 0xa55a0003) ? &lciii_machine : &unsupported_machine;
			break;
		}
		case 0x12:
		{
			unsigned int id = *(volatile unsigned int*)0x5ffffffc;

			model = (id == 0xa55a2221 || id == 0xa55a2225 || id == 0xa55a222e) ? &lc475_machine : &q800_machine;
			break;
		}
		case 0x40:
			model = &q700_machine;
			break;
		case 0x44:
		case 0x46:
		case 0x52:
			model = &q800_machine;
			break;
		case 0x50:
			model = &q900_machine;
			break;
		case 0x10:
			model = &q950_machine;
			break;
		default:
			model = &unsupported_machine;
			break;
		}
	} else {
		model = &unsupported_machine;
	}

	mac68k_machine = *model;
	m68k_cpu       = model->cpu;
}
