#include <sys/device.h>
#include <sys/interrupt.h>
#include <sys/cons.h>
#include <sys/ttydev.h>

#include "../../../dev/via.h"
#include "akbd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Macintosh Plus (M0110/M0110A) keyboard protocol codes. The keyboard
 * responds with the seven-bit scancode in bits 1-7 and bit 0 set; key-up
 * events set bit 7.
 */
static const char m0110_keys[128][2] = {
    [0x01] = {'a', 'A'},
    [0x03] = {'s', 'S'},
    [0x05] = {'d', 'D'},
    [0x07] = {'f', 'F'},
    [0x09] = {'h', 'H'},
    [0x0b] = {'g', 'G'},
    [0x0d] = {'z', 'Z'},
    [0x0f] = {'x', 'X'},
    [0x11] = {'c', 'C'},
    [0x13] = {'v', 'V'},
    [0x17] = {'b', 'B'},
    [0x19] = {'q', 'Q'},
    [0x1b] = {'w', 'W'},
    [0x1d] = {'e', 'E'},
    [0x1f] = {'r', 'R'},
    [0x21] = {'y', 'Y'},
    [0x23] = {'t', 'T'},
    [0x25] = {'1', '!'},
    [0x27] = {'2', '@'},
    [0x29] = {'3', '#'},
    [0x2b] = {'4', '$'},
    [0x2d] = {'6', '^'},
    [0x2f] = {'5', '%'},
    [0x31] = {'=', '+'},
    [0x33] = {'9', '('},
    [0x35] = {'7', '&'},
    [0x37] = {'-', '_'},
    [0x39] = {'8', '*'},
    [0x3b] = {'0', ')'},
    [0x3d] = {']', '}'},
    [0x3f] = {'o', 'O'},
    [0x41] = {'u', 'U'},
    [0x43] = {'[', '{'},
    [0x45] = {'i', 'I'},
    [0x47] = {'p', 'P'},
    [0x49] = {'\r', '\r'},
    [0x4b] = {'l', 'L'},
    [0x4d] = {'j', 'J'},
    [0x4f] = {'\'', '"'},
    [0x51] = {'k', 'K'},
    [0x53] = {';', ':'},
    [0x55] = {'\\', '|'},
    [0x57] = {',', '<'},
    [0x59] = {'/', '?'},
    [0x5b] = {'n', 'N'},
    [0x5d] = {'m', 'M'},
    [0x5f] = {'.', '>'},
    [0x61] = {'\t', '\t'},
    [0x63] = {' ', ' '},
    [0x65] = {'`', '~'},
    [0x67] = {0x7f, 0x7f},
    [0x69] = {'\r', '\r'},
    [0x6b] = {0x1b, 0x1b},
};

enum {
	MACKBD_IDLE,
	MACKBD_SEND,
	MACKBD_RECV,
};

struct mackbd_softc {
	struct device*	  via;
	struct akbd_state state;

	unsigned int ticks;
	unsigned int timeout;
	int	     poll_state;
};

static void mackbd_start(struct mackbd_softc* softc) {
	unsigned char acr = via_read(softc->via, VIA_ACR);

	via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);
	via_write(softc->via, VIA_ACR, (acr & 0xe3) | 0x1c);
	via_write(softc->via, VIA_SR, 0x14); /* instant: return 0x7b if no key */

	softc->timeout	  = 0;
	softc->poll_state = MACKBD_SEND;
}

static void mackbd_response(struct mackbd_softc* softc, unsigned char response) {
	int	    c;
	int	    code;
	int	    down;
	struct tty* tty = ttydev_console();

	if(!(response & 0x01)) return;
	if(response == 0x7b) return;

	code = response & 0x7f;
	down = (response & 0x80) == 0;

	switch(code) {
	case 0x6f:
		softc->state.command = down;
		softc->state.ctrl    = down;
		return;
	case 0x71:
		softc->state.shift = down;
		return;
	case 0x73:
		if(down) softc->state.caps ^= 1;
		return;
	case 0x75:
		softc->state.option = down;
		return;
	}

	if(!down) return;
	if(code >= 128) return;

	c = m0110_keys[code][0];
	if(m0110_keys[code][1] != m0110_keys[code][0]) {
		int alpha = (c >= 'a' && c <= 'z');
		if((softc->state.shift && !(alpha && softc->state.caps)) || (!softc->state.shift && alpha && softc->state.caps)) c = m0110_keys[code][1];
	}

	c = akbd_apply_modifiers(&softc->state, c);
	if(c >= 0) tty_input(tty, (unsigned char)c, 0);
}

static void mackbd_irq(void* arg, unsigned char ifr) {
	struct mackbd_softc* softc = arg;
	unsigned char	     response;

	if(!(ifr & VIA_INT_KBRDY)) return;

	response = via_read(softc->via, VIA_SR);

	switch(softc->poll_state) {
	case MACKBD_SEND:
		/* The command has been clocked out; turn the shifter around. */
		via_write(softc->via, VIA_ACR, (via_read(softc->via, VIA_ACR) & 0xe3) | 0x0c);
		via_write(softc->via, VIA_SR, 0);
		softc->timeout	  = 0;
		softc->poll_state = MACKBD_RECV;
		break;
	case MACKBD_RECV:
		softc->poll_state = MACKBD_IDLE;
		mackbd_response(softc, response);
		break;
	}
}

static void mackbd_tick(void* arg) {
	struct mackbd_softc* softc = arg;

	softc->ticks++;

	if(softc->poll_state == MACKBD_IDLE) {
		if((softc->ticks & 3) == 0) mackbd_start(softc);
	} else if(++softc->timeout > 20) {
		/* No clock from the keyboard: put the shifter back in input
		   mode and try again later. */
		via_write(softc->via, VIA_ACR, (via_read(softc->via, VIA_ACR) & 0xe3) | 0x0c);
		via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);
		softc->poll_state = MACKBD_IDLE;
	}
}

static const struct via_intr_ops mackbd_intr_ops = {
    mackbd_irq,
    mackbd_tick,
};

static int mackbd_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int mackbd_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct mackbd_softc* softc;
	unsigned char	     acr;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));
	softc->via = parent;

	/* Put the VIA shift register in input mode and discard any stale
	   byte left over from the firmware. */
	acr = via_read(parent, VIA_ACR);
	via_write(parent, VIA_ACR, (acr & 0xe3) | 0x0c);
	(void)via_read(parent, VIA_SR);
	via_write(parent, VIA_IFR, VIA_INT_KBRDY);

	if(via_intr_register(parent, &mackbd_intr_ops, softc) != 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	return 0;
}

static void mackbd_detach(struct device* self) {
	struct mackbd_softc* softc = self->softc;

	if(softc == NULL) return;

	free(softc);
	self->softc = NULL;
}

struct device_driver mackbd_driver = {
    "mackbd",
    mackbd_match,
    mackbd_attach,
    NULL,
    mackbd_detach,
    NULL};
