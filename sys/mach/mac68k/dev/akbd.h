#ifndef __MACH_MAC68K_AKBD_H__
#define __MACH_MAC68K_AKBD_H__

#include <sys/tty.h>

struct akbd_state {
	unsigned int shift;
	unsigned int caps;
	unsigned int ctrl;
	unsigned int option;
	unsigned int command;
};

int  akbd_apply_modifiers(struct akbd_state* state, int c);
void akbd_modifier(unsigned int* state, int down);
void akbd_emit(struct tty* tty, struct akbd_state* state, int c);

#endif
