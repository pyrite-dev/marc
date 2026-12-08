#include "akbd.h"

#include <sys/tty.h>

#include <stddef.h>

int akbd_apply_modifiers(struct akbd_state* state, int c) {
	if(c == 0) return -1;

	if(state->ctrl) {
		if(c >= 'a' && c <= 'z') return c - 'a' + 1;
		if(c >= 'A' && c <= 'Z') return c - 'A' + 1;

		switch(c) {
		case ' ':
		case '@':
		case '2':
			return 0x00;
		case '[':
		case '{':
		case '3':
			return 0x1b;
		case '\\':
		case '|':
		case '4':
			return 0x1c;
		case ']':
		case '}':
		case '5':
			return 0x1d;
		case '^':
		case '6':
			return 0x1e;
		case '_':
		case '-':
		case '7':
			return 0x1f;
		case '?':
			return 0x7f;
		}
	}

	return c;
}

void akbd_modifier(unsigned int* state, int down) {
	if(down) {
		(*state)++;
	} else if(*state != 0) {
		(*state)--;
	}
}

void akbd_emit(struct tty* tty, struct akbd_state* state, int c) {
	if(tty == NULL) return;

	c = akbd_apply_modifiers(state, c);
	if(c < 0) return;

	if((state->option != 0 || state->command != 0) && state->ctrl == 0 && c != 0x1b) tty_input(tty, 0x1b, 0);

	tty_input(tty, (unsigned char)c, 0);
}
