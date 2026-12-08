#include "akbd.h"

#include <stddef.h>

int akbd_apply_modifiers(struct akbd_state* state, int c) {
	if(c == 0) return -1;

	if(state->ctrl) {
		if(c >= 'a' && c <= 'z') return c - 'a' + 1;
		if(c >= 'A' && c <= 'Z') return c - 'A' + 1;

		switch(c) {
		case '[':
		case '{':
			return 0x1b;
		case '\\':
		case '|':
			return 0x1c;
		case ']':
		case '}':
			return 0x1d;
		case '^':
			return 0x1e;
		case '_':
			return 0x1f;
		case '@':
			return 0x00;
		case '?':
			return 0x7f;
		}
	}

	return c;
}
