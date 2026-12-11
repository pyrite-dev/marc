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
	MAC68K_MODEL_UNSUPPORTED,
};

struct mac68k_machine_info {
	const char* name;
	int	    model;
	int	    cpu;
	int	    adb;
	int	    nubus;

	paddr_t via_addr;
	paddr_t via_stride;
	paddr_t via_irq;
	paddr_t via_speed;
	paddr_t via_clock;

	paddr_t scc_addr;
	paddr_t scc_waddr;
	paddr_t scc_irq;
	paddr_t scc_clock;
	paddr_t scc_baud;

	paddr_t ncr_addr;
	paddr_t ncr_waddr;
	paddr_t ncr_stride;

	paddr_t iwm_addr;
	paddr_t iwm_stride;
};

__BEGIN_EXTERN_C__

extern struct mac68k_machine_info mac68k_machine;

void mac68k_identify(void);

__END_EXTERN_C__

#endif
