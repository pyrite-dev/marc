#include <sys/device.h>
#include <sys/interrupt.h>
#include <sys/cons.h>
#include <sys/ttydev.h>

#include "../../../dev/via.h"
#include "akbd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* TODO: handle other adb devices like mouse and sepaarte the keyboard part to akbd (unified with mackbd) like in most bsds */

#define ADB_TALK_R0  0x2c /* address 2, talk register 0 */
#define ADB_ST_MASK  0x30
#define ADB_CTLR_IRQ 0x08

/*
 * ADB keyboard codes from the Apple Extended Keyboard register 0 layout.
 */
static const char extkbd_keys[128][2] = {
    [0x00] = {'a', 'A'},
    [0x01] = {'s', 'S'},
    [0x02] = {'d', 'D'},
    [0x03] = {'f', 'F'},
    [0x04] = {'h', 'H'},
    [0x05] = {'g', 'G'},
    [0x06] = {'z', 'Z'},
    [0x07] = {'x', 'X'},
    [0x08] = {'c', 'C'},
    [0x09] = {'v', 'V'},
    [0x0b] = {'b', 'B'},
    [0x0c] = {'q', 'Q'},
    [0x0d] = {'w', 'W'},
    [0x0e] = {'e', 'E'},
    [0x0f] = {'r', 'R'},
    [0x10] = {'y', 'Y'},
    [0x11] = {'t', 'T'},
    [0x12] = {'1', '!'},
    [0x13] = {'2', '@'},
    [0x14] = {'3', '#'},
    [0x15] = {'4', '$'},
    [0x16] = {'6', '^'},
    [0x17] = {'5', '%'},
    [0x18] = {'=', '+'},
    [0x19] = {'9', '('},
    [0x1a] = {'7', '&'},
    [0x1b] = {'-', '_'},
    [0x1c] = {'8', '*'},
    [0x1d] = {'0', ')'},
    [0x1e] = {']', '}'},
    [0x1f] = {'o', 'O'},
    [0x20] = {'u', 'U'},
    [0x21] = {'[', '{'},
    [0x22] = {'i', 'I'},
    [0x23] = {'p', 'P'},
    [0x24] = {'\r', '\r'},
    [0x25] = {'l', 'L'},
    [0x26] = {'j', 'J'},
    [0x27] = {'\'', '"'},
    [0x28] = {'k', 'K'},
    [0x29] = {';', ':'},
    [0x2a] = {'\\', '|'},
    [0x2b] = {',', '<'},
    [0x2c] = {'/', '?'},
    [0x2d] = {'n', 'N'},
    [0x2e] = {'m', 'M'},
    [0x2f] = {'.', '>'},
    [0x30] = {'\t', '\t'},
    [0x31] = {' ', ' '},
    [0x32] = {'`', '~'},
    [0x33] = {0x7f, 0x7f},
    [0x34] = {'\r', '\r'},
    [0x35] = {0x1b, 0x1b},
    [0x75] = {0x7f, 0x7f},
};

enum {
	ADB_IDLE,
	ADB_SEND,
	ADB_FIRST,
	ADB_READ,
};

struct adb_softc {
	struct device*	  via;
	struct akbd_state state;

	unsigned int ticks;
	unsigned int timeout;

	int	      poll_state;
	unsigned char reply[4];
	int	      reply_len;
	int	      saw_echo;
};

static void adb_delay(void) {
	volatile unsigned int i;

	for(i = 0; i < 300; i++);
}

static void adb_key(struct adb_softc* softc, unsigned char response) {
	int	    c;
	int	    code;
	int	    down;
	struct tty* tty = ttydev_console();

	if(response == 0xff) return;

	code = response & 0x7f;
	down = (response & 0x80) == 0;

	switch(code) {
	case 0x36:
	case 0x7d:
		akbd_modifier(&softc->state.ctrl, down);
		return;
	case 0x37:
		akbd_modifier(&softc->state.command, down);
		return;
	case 0x38:
	case 0x7b:
		akbd_modifier(&softc->state.shift, down);
		return;
	case 0x39:
		if(down) softc->state.caps ^= 1;
		return;
	case 0x3a:
	case 0x7c:
		akbd_modifier(&softc->state.option, down);
		return;
	}

	if(!down) return;
	if(code >= 128) return;

	c = extkbd_keys[code][0];
	if(extkbd_keys[code][1] != extkbd_keys[code][0]) {
		int alpha = (c >= 'a' && c <= 'z');
		if((softc->state.shift && !(alpha && softc->state.caps)) || (!softc->state.shift && alpha && softc->state.caps)) c = extkbd_keys[code][1];
	}

	akbd_emit(tty, &softc->state, c);
}

static void adb_process_reply(struct adb_softc* softc) {
	int i;

	for(i = 0; i < softc->reply_len; i++) adb_key(softc, softc->reply[i]);

	softc->reply_len = 0;
}

static void adb_bus_reset(struct adb_softc* softc) {
	unsigned char	      acr = via_read(softc->via, VIA_ACR);
	volatile unsigned int i;

	via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);
	via_write(softc->via, VIA_ACR, acr | 0x10);
	via_write(softc->via, VIA_SR, 0x00); /* ADB bus reset */
	via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x00);

	for(i = 0; i < 20000; i++)
		if(via_read(softc->via, VIA_IFR) & VIA_INT_KBRDY) break;

	via_write(softc->via, VIA_ACR, (via_read(softc->via, VIA_ACR) & ~0x10) | 0x0c);
	(void)via_read(softc->via, VIA_SR);
	via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x30);
	via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);

	/* Global reset low time. */
	for(i = 0; i < 20000; i++);
}

static void adb_idle(struct adb_softc* softc) {
	via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x30);
	via_write(softc->via, VIA_ACR, (via_read(softc->via, VIA_ACR) & ~0x10) | 0x0c);
	via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);

	softc->poll_state = ADB_IDLE;
	softc->timeout	  = 0;
	softc->reply_len  = 0;
	softc->saw_echo	  = 0;
}

static void adb_start(struct adb_softc* softc) {
	unsigned char acr = via_read(softc->via, VIA_ACR);

	via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);
	via_write(softc->via, VIA_ACR, acr | 0x10);
	via_write(softc->via, VIA_SR, ADB_TALK_R0);
	via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x00);

	softc->poll_state = ADB_SEND;
	softc->timeout	  = 0;
	softc->reply_len  = 0;
	softc->saw_echo	  = 0;
}

static void adb_irq(void* arg, unsigned char ifr) {
	struct adb_softc* softc = arg;
	unsigned char	  x;
	unsigned char	  status;

	if(!(ifr & VIA_INT_KBRDY)) return;

	adb_delay();
	status = via_read(softc->via, VIA_ORB) & (ADB_ST_MASK | ADB_CTLR_IRQ);

	if(softc->poll_state == ADB_SEND) {
		/* The command byte has been clocked in.  Switch the shifter
		   around and go to state 1, which tells the transceiver to
		   run the Talk and clock the first reply byte out. */
		(void)via_read(softc->via, VIA_SR);
		via_write(softc->via, VIA_ACR, (via_read(softc->via, VIA_ACR) & ~0x10) | 0x0c);
		via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x10);
		softc->timeout	  = 0;
		softc->reply_len  = 0;
		softc->saw_echo	  = 0;
		softc->poll_state = ADB_FIRST;
		return;
	}

	x = via_read(softc->via, VIA_SR);

	switch(softc->poll_state) {
	case ADB_IDLE:
		/* An autopoll report starts with a copy of the Talk command. */
		if(x == ADB_TALK_R0) {
			via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x10);
			softc->timeout	  = 0;
			softc->reply_len  = 0;
			softc->saw_echo	  = 0;
			softc->poll_state = ADB_FIRST;
		}
		break;

	case ADB_FIRST:
		softc->timeout = 0;

		if(x == ADB_TALK_R0) {
			softc->saw_echo = 1;
			break;
		}

		if(x == 0x00 && softc->saw_echo) {
			adb_process_reply(softc);
			adb_idle(softc);
			break;
		}

		softc->reply[softc->reply_len++] = x;
		via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x20);
		softc->poll_state = ADB_READ;
		break;

	case ADB_READ:
		softc->timeout = 0;

		if(x == 0x00 && (softc->reply_len >= 2 || !(status & ADB_CTLR_IRQ))) {
			adb_process_reply(softc);
			adb_idle(softc);
			break;
		}

		if(x == 0xff && !(status & ADB_CTLR_IRQ) && softc->reply_len >= 2) {
			adb_process_reply(softc);
			adb_idle(softc);
			break;
		}

		if(softc->reply_len < (int)sizeof(softc->reply)) softc->reply[softc->reply_len++] = x;

		if((via_read(softc->via, VIA_ORB) & ADB_ST_MASK) == 0x10)
			via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x20);
		else
			via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x10);
		break;
	}
}

static void adb_tick(void* arg) {
	struct adb_softc* softc = arg;

	softc->ticks++;

	if(softc->poll_state == ADB_IDLE) {
		if((softc->ticks & 7) == 0) adb_start(softc);
	} else if(++softc->timeout > 20) {
		adb_process_reply(softc);
		adb_idle(softc);
	}
}

static const struct via_intr_ops adb_intr_ops = {
    adb_irq,
    adb_tick,
};

static int adb_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int adb_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct adb_softc* softc;
	unsigned char	  acr;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));
	softc->via = parent;

	/* PB3 is the modem's interrupt input; PB4/PB5 are the ADB state
	   outputs. The shift register is clocked externally by the modem. */
	via_write(parent, VIA_DDRB, (via_read(parent, VIA_DDRB) | ADB_ST_MASK) & ~ADB_CTLR_IRQ);
	via_write(parent, VIA_ORB, via_read(parent, VIA_ORB) | ADB_ST_MASK);

	acr = via_read(parent, VIA_ACR);
	via_write(parent, VIA_ACR, (acr & ~0x1c) | 0x0c);
	(void)via_read(parent, VIA_SR);
	via_write(parent, VIA_IFR, VIA_INT_KBRDY);

	adb_bus_reset(softc);

	if(via_intr_register(parent, &adb_intr_ops, softc) != 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	return 0;
}

static void adb_detach(struct device* self) {
	struct adb_softc* softc = self->softc;

	if(softc == NULL) return;

	free(softc);
	self->softc = NULL;
}

struct device_driver adb_driver = {
    "adb",
    adb_match,
    adb_attach,
    NULL,
    adb_detach,
    NULL};
