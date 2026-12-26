#ifndef __MACHINE_MAC_MACHINE_H__
#define __MACHINE_MAC_MACHINE_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#include <machine/cpu.h>

enum mac68k_model {
	MAC68K_MODEL_UNKNOWN = 0,
	MAC68K_MODEL_EARLY,
	MAC68K_MODEL_PLUS,
	MAC68K_MODEL_SE,
	MAC68K_MODEL_II,
	MAC68K_MODEL_LC,
	MAC68K_MODEL_LCII,
	MAC68K_MODEL_LCIII,
	MAC68K_MODEL_QUADRA700,
	MAC68K_MODEL_QUADRA800,
	MAC68K_MODEL_LC475,
	MAC68K_MODEL_QUADRA900,
	MAC68K_MODEL_QUADRA950,
	MAC68K_MODEL_UNSUPPORTED,
};

enum mac68k_adb_type {
	MAC68K_ADB_NONE = 0,
	MAC68K_ADB_MACKBD,
	MAC68K_ADB_DIRECT,
	MAC68K_ADB_EGRET,
	MAC68K_ADB_CUDA,
};

enum mac68k_via2_type {
	MAC68K_VIA2_NONE = 0,
	MAC68K_VIA2_VIA,
	MAC68K_VIA2_RBV,
};

struct mac68k_machine_info {
	const char* name;
	int	    model;
	int	    cpu;
	int	    adb;
	int	    nubus;
	int	    video_bpp;
	paddr_t	    video_base;

	paddr_t via_addr;
	paddr_t via_stride;
	paddr_t via_irq;
	paddr_t via_speed;
	paddr_t via_clock;

	int	via2_type;
	paddr_t via2_addr;
	paddr_t via2_stride;
	paddr_t via2_irq;

	paddr_t scc_addr;
	paddr_t scc_waddr;
	paddr_t scc_irq;
	paddr_t scc_clock;
	paddr_t scc_baud;

	paddr_t ncr_addr;
	paddr_t ncr_waddr;
	paddr_t ncr_stride;

	paddr_t esp_addr;
	paddr_t esp_pdma;

	paddr_t iwm_addr;
	paddr_t iwm_stride;
};

__BEGIN_EXTERN_C__

extern struct mac68k_machine_info mac68k_machine;

void mac68k_identify(void);
paddr_t mac68k_framebuffer_address(void);

__END_EXTERN_C__

#endif
