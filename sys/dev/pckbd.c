#include <sys/cons.h>
#include <sys/device.h>
#include <sys/interrupt.h>
#include <sys/io.h>
#include <sys/tty.h>
#include <sys/ttydev.h>
#include <sys/cdev.h>
#include <sys/major.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/ioctl.h>
#include <sys/proc.h>
#include <sys/select.h>
#include <sys/spinlock.h>
#include <sys/waiter.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* TODO: separate i8042 driver code from pckbd */

#define PCKBD_DATA    0x60
#define PCKBD_COMMAND 0x64

#define PCKBD_STATUS_OBF     0x01 /* output buffer full */
#define PCKBD_STATUS_IBF     0x02 /* input buffer full */
#define PCKBD_STATUS_AUX     0x20 /* data came from the auxiliary port */
#define PCKBD_STATUS_TIMEOUT 0x40
#define PCKBD_STATUS_PARITY  0x80

#define PCKBD_CMD_READ_CONFIG  0x20
#define PCKBD_CMD_WRITE_CONFIG 0x60
#define PCKBD_CMD_DISABLE_KBD  0xad
#define PCKBD_CMD_ENABLE_KBD   0xae
#define PCKBD_CMD_DISABLE_AUX  0xa7
#define PCKBD_CMD_ENABLE_AUX   0xa8
#define PCKBD_CMD_WRITE_AUX    0xd4

#define PCKBD_MOUSE_SET_DEFAULTS 0xf6
#define PCKBD_MOUSE_ENABLE	 0xf4
#define PCKBD_MOUSE_GET_ID	 0xf2
#define PCKBD_MOUSE_RESET	 0xff
#define PCKBD_MOUSE_BAT_OK	 0xaa

#define PCKBD_CONFIG_IRQ1	 0x01
#define PCKBD_CONFIG_IRQ12	 0x02
#define PCKBD_CONFIG_DISABLE_KBD 0x10
#define PCKBD_CONFIG_DISABLE_AUX 0x20
#define PCKBD_CONFIG_TRANSLATE	 0x40

#define PCKBD_KBD_SET_SCAN 0xf0
#define PCKBD_KBD_ENABLE   0xf4

#define PCKBD_KBD_ACK	 0xfa
#define PCKBD_KBD_RESEND 0xfe

#define PCKBD_TIMEOUT 100000

struct pckbd_state {
	unsigned int shift;
	unsigned int ctrl;
	unsigned int alt;
	unsigned int lshift;
	unsigned int rshift;
	unsigned int lctrl;
	unsigned int rctrl;
	unsigned int lalt;
	unsigned int ralt;
	unsigned int caps;
	unsigned int caps_down;
	unsigned int num;
	unsigned int num_down;
	unsigned int extended;
	unsigned int e1;

	/* Native set 2 decoder state. */
	unsigned int set2_extended;
	unsigned int set2_release;
	unsigned int set2_e1;
};

struct pckbd_softc {
	unsigned short data_port;
	unsigned short command_port;

	unsigned int vector;
	unsigned int aux_vector;
	unsigned int scancode_set;

	unsigned char  aux_queue[256];
	unsigned int   aux_head;
	unsigned int   aux_tail;
	unsigned int   aux_count;
	unsigned int   aux_open;
	unsigned int   aux_present;
	spinlock_t     aux_lock;
	waiter_t       aux_rwait;
	struct selinfo aux_sel;

	unsigned char  kbd_queue[256];
	unsigned int   kbd_head;
	unsigned int   kbd_tail;
	unsigned int   kbd_count;
	unsigned int   kbd_open;
	spinlock_t     kbd_lock;
	waiter_t       kbd_rwait;
	struct selinfo kbd_sel;

	struct pckbd_state state;
};

/*
 * US keyboard scancode set 1 map.
 */
static const unsigned char set1_keys[128][2] = {
    [0x01] = {0x1b, 0x1b}, /* Escape */
    [0x02] = {'1', '!'},
    [0x03] = {'2', '@'},
    [0x04] = {'3', '#'},
    [0x05] = {'4', '$'},
    [0x06] = {'5', '%'},
    [0x07] = {'6', '^'},
    [0x08] = {'7', '&'},
    [0x09] = {'8', '*'},
    [0x0a] = {'9', '('},
    [0x0b] = {'0', ')'},
    [0x0c] = {'-', '_'},
    [0x0d] = {'=', '+'},
    [0x0e] = {0x7f, 0x7f}, /* Backspace */
    [0x0f] = {'\t', '\t'},
    [0x10] = {'q', 'Q'},
    [0x11] = {'w', 'W'},
    [0x12] = {'e', 'E'},
    [0x13] = {'r', 'R'},
    [0x14] = {'t', 'T'},
    [0x15] = {'y', 'Y'},
    [0x16] = {'u', 'U'},
    [0x17] = {'i', 'I'},
    [0x18] = {'o', 'O'},
    [0x19] = {'p', 'P'},
    [0x1a] = {'[', '{'},
    [0x1b] = {']', '}'},
    [0x1c] = {'\r', '\r'},
    [0x1e] = {'a', 'A'},
    [0x1f] = {'s', 'S'},
    [0x20] = {'d', 'D'},
    [0x21] = {'f', 'F'},
    [0x22] = {'g', 'G'},
    [0x23] = {'h', 'H'},
    [0x24] = {'j', 'J'},
    [0x25] = {'k', 'K'},
    [0x26] = {'l', 'L'},
    [0x27] = {';', ':'},
    [0x28] = {'\'', '"'},
    [0x29] = {'`', '~'},
    [0x2b] = {'\\', '|'},
    [0x2c] = {'z', 'Z'},
    [0x2d] = {'x', 'X'},
    [0x2e] = {'c', 'C'},
    [0x2f] = {'v', 'V'},
    [0x30] = {'b', 'B'},
    [0x31] = {'n', 'N'},
    [0x32] = {'m', 'M'},
    [0x33] = {',', '<'},
    [0x34] = {'.', '>'},
    [0x35] = {'/', '?'},
    [0x37] = {'*', '*'}, /* Keypad * */
    [0x39] = {' ', ' '},
    [0x4a] = {'-', '-'},  /* Keypad - */
    [0x4e] = {'+', '+'},  /* Keypad + */
    [0x53] = {'.', '.'},  /* Keypad . */
    [0x56] = {'\\', '|'}, /* OEM 102 key */
};

/*
 * US keyboard scancode set 2 map.
 */
static const unsigned char set2_keys[0x84][2] = {
    [0x0d] = {'\t', '\t'}, /* Tab */
    [0x0e] = {'`', '~'},
    [0x15] = {'q', 'Q'},
    [0x16] = {'1', '!'},
    [0x1a] = {'z', 'Z'},
    [0x1b] = {'s', 'S'},
    [0x1c] = {'a', 'A'},
    [0x1d] = {'w', 'W'},
    [0x1e] = {'2', '@'},
    [0x21] = {'c', 'C'},
    [0x22] = {'x', 'X'},
    [0x23] = {'d', 'D'},
    [0x24] = {'e', 'E'},
    [0x25] = {'4', '$'},
    [0x26] = {'3', '#'},
    [0x29] = {' ', ' '},
    [0x2a] = {'v', 'V'},
    [0x2b] = {'f', 'F'},
    [0x2c] = {'t', 'T'},
    [0x2d] = {'r', 'R'},
    [0x2e] = {'5', '%'},
    [0x31] = {'n', 'N'},
    [0x32] = {'b', 'B'},
    [0x33] = {'h', 'H'},
    [0x34] = {'g', 'G'},
    [0x35] = {'y', 'Y'},
    [0x36] = {'6', '^'},
    [0x3a] = {'m', 'M'},
    [0x3b] = {'j', 'J'},
    [0x3c] = {'u', 'U'},
    [0x3d] = {'7', '&'},
    [0x3e] = {'8', '*'},
    [0x41] = {',', '<'},
    [0x42] = {'k', 'K'},
    [0x43] = {'i', 'I'},
    [0x44] = {'o', 'O'},
    [0x45] = {'0', ')'},
    [0x46] = {'9', '('},
    [0x49] = {'.', '>'},
    [0x4a] = {'/', '?'},
    [0x4b] = {'l', 'L'},
    [0x4c] = {';', ':'},
    [0x4d] = {'p', 'P'},
    [0x4e] = {'-', '_'},
    [0x52] = {'\'', '"'},
    [0x54] = {'[', '{'},
    [0x55] = {'=', '+'},
    [0x5a] = {'\r', '\r'}, /* Enter */
    [0x5b] = {']', '}'},
    [0x5d] = {'\\', '|'},
    [0x66] = {0x7f, 0x7f}, /* Backspace */
    [0x71] = {'.', '.'},   /* Keypad . */
    [0x76] = {0x1b, 0x1b}, /* Escape */
    [0x79] = {'+', '+'},   /* Keypad + */
    [0x7b] = {'-', '-'},   /* Keypad - */
    [0x7c] = {'*', '*'},   /* Keypad * */
};

static const unsigned char set2_ext_keys[0x80] = {
    [0x11] = 0x38, /* Right Alt */
    [0x14] = 0x1d, /* Right Ctrl */
    [0x2f] = 0xdd, /* Compose */
    [0x4a] = 0xb5, /* Keypad / */
    [0x5a] = 0x1c, /* Keypad Enter */
    [0x69] = 0x4f, /* End */
    [0x6b] = 0x4b, /* Left */
    [0x6c] = 0x47, /* Home */
    [0x70] = 0x52, /* Insert */
    [0x71] = 0x53, /* Delete */
    [0x72] = 0x50, /* Down */
    [0x74] = 0x4d, /* Right */
    [0x75] = 0x48, /* Up */
    [0x7a] = 0x51, /* Page Down */
    [0x7c] = 0x37, /* Print Screen */
    [0x7d] = 0x49, /* Page Up */
    [0x7e] = 0x46, /* Ctrl-Break */
};

static int pckbd_wait_write(struct pckbd_softc* softc) {
	int i;

	for(i = 0; i < PCKBD_TIMEOUT; i++) {
		if(!(inb(softc->command_port) & PCKBD_STATUS_IBF)) return 0;
	}

	return -1;
}

static int pckbd_wait_read(struct pckbd_softc* softc) {
	int i;

	for(i = 0; i < PCKBD_TIMEOUT; i++) {
		if(inb(softc->command_port) & PCKBD_STATUS_OBF) return 0;
	}

	return -1;
}

static int pckbd_write_data(struct pckbd_softc* softc, unsigned char data) {
	if(pckbd_wait_write(softc) != 0) return -1;

	outb(softc->data_port, data);

	return 0;
}

static int pckbd_write_command(struct pckbd_softc* softc, unsigned char command) {
	if(pckbd_wait_write(softc) != 0) return -1;

	outb(softc->command_port, command);

	return 0;
}

static int pckbd_read_data(struct pckbd_softc* softc, unsigned char* data) {
	if(pckbd_wait_read(softc) != 0) return -1;

	*data = inb(softc->data_port);

	return 0;
}

static void pckbd_flush(struct pckbd_softc* softc) {
	int i;

	for(i = 0; i < 64; i++) {
		if(!(inb(softc->command_port) & PCKBD_STATUS_OBF)) break;

		(void)inb(softc->data_port);
	}
}

static int pckbd_keyboard_command(struct pckbd_softc* softc, unsigned char command) {
	unsigned char response;
	int	      i;

	for(i = 0; i < 3; i++) {
		if(pckbd_write_data(softc, command) != 0) return -1;
		if(pckbd_read_data(softc, &response) != 0) return -1;

		if(response == PCKBD_KBD_ACK) return 0;
		if(response != PCKBD_KBD_RESEND) return -1;
	}

	return -1;
}

static int pckbd_keyboard_command_data(struct pckbd_softc* softc, unsigned char command, unsigned char data) {
	if(pckbd_keyboard_command(softc, command) != 0) return -1;

	if(pckbd_write_data(softc, data) != 0) return -1;
	if(pckbd_read_data(softc, &data) != 0) return -1;

	return data == PCKBD_KBD_ACK ? 0 : -1;
}

static int pckbd_read_aux(struct pckbd_softc* softc, unsigned char* data, int timeout) {
	unsigned char status;
	int	      i;

	for(i = 0; i < timeout; i++) {
		status = inb(softc->command_port);
		if(!(status & PCKBD_STATUS_OBF)) continue;

		*data = inb(softc->data_port);
		if(status & PCKBD_STATUS_AUX) return 0;
	}

	return -1;
}

static int pckbd_aux_command(struct pckbd_softc* softc, unsigned char command) {
	unsigned char response;
	int	      i;

	for(i = 0; i < 3; i++) {
		if(pckbd_write_command(softc, PCKBD_CMD_WRITE_AUX) != 0) return -1;
		if(pckbd_write_data(softc, command) != 0) return -1;
		if(pckbd_read_aux(softc, &response, PCKBD_TIMEOUT) != 0) return -1;

		if(response == PCKBD_KBD_ACK) return 0;
		if(response != PCKBD_KBD_RESEND) return -1;
	}

	return -1;
}

static int pckbd_aux_command_data(struct pckbd_softc* softc, unsigned char command, unsigned char* data, int timeout) {
	if(pckbd_aux_command(softc, command) != 0) return -1;

	return pckbd_read_aux(softc, data, timeout);
}

static int pckbd_aux_probe(struct pckbd_softc* softc) {
	unsigned char id;
	unsigned char bat;

	pckbd_flush(softc);

	if(pckbd_aux_command_data(softc, PCKBD_MOUSE_GET_ID, &id, PCKBD_TIMEOUT) != 0) return -1;
	if(id != 0x00 && id != 0x03 && id != 0x04) return -1;

	if(pckbd_aux_command(softc, PCKBD_MOUSE_RESET) != 0) return -1;
	if(pckbd_read_aux(softc, &bat, PCKBD_TIMEOUT * 20) != 0) return -1;
	if(bat != PCKBD_MOUSE_BAT_OK) return -1;
	if(pckbd_read_aux(softc, &id, PCKBD_TIMEOUT) != 0) return -1;
	if(id != 0x00 && id != 0x03 && id != 0x04) return -1;

	if(pckbd_aux_command(softc, PCKBD_MOUSE_SET_DEFAULTS) != 0) return -1;
	if(pckbd_aux_command(softc, PCKBD_MOUSE_ENABLE) != 0) return -1;

	return 0;
}

static void pckbd_init(struct pckbd_softc* softc) {
	unsigned char config;

	pckbd_write_command(softc, PCKBD_CMD_DISABLE_KBD);
	pckbd_flush(softc);

	if(pckbd_write_command(softc, PCKBD_CMD_READ_CONFIG) == 0 && pckbd_read_data(softc, &config) == 0) {
		config |= PCKBD_CONFIG_IRQ1 | PCKBD_CONFIG_IRQ12 | PCKBD_CONFIG_TRANSLATE;
		config &= ~(PCKBD_CONFIG_DISABLE_AUX | PCKBD_CONFIG_DISABLE_KBD);

		pckbd_write_command(softc, PCKBD_CMD_WRITE_CONFIG);
		pckbd_write_data(softc, config);

		pckbd_flush(softc);
	}

	pckbd_write_command(softc, PCKBD_CMD_ENABLE_KBD);
	pckbd_flush(softc);

	pckbd_keyboard_command_data(softc, PCKBD_KBD_SET_SCAN, 2);
	softc->scancode_set = 1;

	pckbd_keyboard_command(softc, PCKBD_KBD_ENABLE);
	pckbd_flush(softc);

	pckbd_write_command(softc, PCKBD_CMD_ENABLE_AUX);
	if(pckbd_aux_probe(softc) != 0)
		pckbd_write_command(softc, PCKBD_CMD_DISABLE_AUX);
	else
		softc->aux_present = 1;
	pckbd_flush(softc);
}

static void pckbd_emit(struct pckbd_softc* softc, const char* string) {
	struct tty* tty = ttydev_console();

	if(tty == NULL || softc->kbd_open) return;

	while(*string != 0) tty_input(tty, (unsigned char)*string++, 0);
}

static int pckbd_control(int c) {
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

	return c;
}

static void pckbd_character(struct pckbd_softc* softc, int c) {
	struct tty* tty = ttydev_console();

	if(tty == NULL || c < 0 || softc->kbd_open) return;

	if(softc->state.alt && !softc->state.ctrl && c != 0x1b) tty_input(tty, 0x1b, 0);

	tty_input(tty, (unsigned char)c, 0);
}

static void pckbd_modifier_key(struct pckbd_softc* softc, unsigned int* key, int released) {
	*key = released ? 0 : 1;

	softc->state.shift = softc->state.lshift || softc->state.rshift;
	softc->state.ctrl  = softc->state.lctrl || softc->state.rctrl;
	softc->state.alt   = softc->state.lalt || softc->state.ralt;
}

static void pckbd_toggle(unsigned int* lock, unsigned int* down, int released) {
	if(released) {
		*down = 0;
	} else if(!*down) {
		*down = 1;
		*lock ^= 1;
	}
}

static void pckbd_character_key(struct pckbd_softc* softc, const unsigned char* chars) {
	int c;

	if(chars == NULL || chars[0] == 0) return;

	c = chars[0];

	if(c >= 'a' && c <= 'z') {
		if((softc->state.shift != 0) ^ (softc->state.caps != 0)) c = chars[1];
	} else if(softc->state.shift != 0) {
		c = chars[1];
	}

	if(softc->state.ctrl != 0) c = pckbd_control(c);

	pckbd_character(softc, c);
}

static void pckbd_keypad(struct pckbd_softc* softc, int code) {
	switch(code) {
	case 0x4a:
		pckbd_emit(softc, "-");
		return;
	case 0x4e:
		pckbd_emit(softc, "+");
		return;
	case 0x53:
		pckbd_emit(softc, softc->state.num ? "." : "\033[3~");
		return;
	}

	if(softc->state.num) {
		switch(code) {
		case 0x47:
			pckbd_emit(softc, "7");
			break;
		case 0x48:
			pckbd_emit(softc, "8");
			break;
		case 0x49:
			pckbd_emit(softc, "9");
			break;
		case 0x4b:
			pckbd_emit(softc, "4");
			break;
		case 0x4c:
			pckbd_emit(softc, "5");
			break;
		case 0x4d:
			pckbd_emit(softc, "6");
			break;
		case 0x4f:
			pckbd_emit(softc, "1");
			break;
		case 0x50:
			pckbd_emit(softc, "2");
			break;
		case 0x51:
			pckbd_emit(softc, "3");
			break;
		case 0x52:
			pckbd_emit(softc, "0");
			break;
		}

		return;
	}

	switch(code) {
	case 0x47:
		pckbd_emit(softc, "\033[H");
		break;
	case 0x48:
		pckbd_emit(softc, "\033[A");
		break;
	case 0x49:
		pckbd_emit(softc, "\033[5~");
		break;
	case 0x4b:
		pckbd_emit(softc, "\033[D");
		break;
	case 0x4c:
		pckbd_emit(softc, "\033[G");
		break;
	case 0x4d:
		pckbd_emit(softc, "\033[C");
		break;
	case 0x4f:
		pckbd_emit(softc, "\033[F");
		break;
	case 0x50:
		pckbd_emit(softc, "\033[B");
		break;
	case 0x51:
		pckbd_emit(softc, "\033[6~");
		break;
	case 0x52:
		pckbd_emit(softc, "\033[2~");
		break;
	}
}

static void pckbd_extended(struct pckbd_softc* softc, int code, int released) {
	if(released) return;

	switch(code) {
	case 0x1c:
		pckbd_emit(softc, "\r"); /* Keypad Enter */
		break;
	case 0x35:
		pckbd_emit(softc, "/"); /* Keypad / */
		break;
	case 0x47:
		pckbd_emit(softc, "\033[H");
		break;
	case 0x48:
		pckbd_emit(softc, "\033[A");
		break;
	case 0x49:
		pckbd_emit(softc, "\033[5~");
		break;
	case 0x4b:
		pckbd_emit(softc, "\033[D");
		break;
	case 0x4d:
		pckbd_emit(softc, "\033[C");
		break;
	case 0x4f:
		pckbd_emit(softc, "\033[F");
		break;
	case 0x50:
		pckbd_emit(softc, "\033[B");
		break;
	case 0x51:
		pckbd_emit(softc, "\033[6~");
		break;
	case 0x52:
		pckbd_emit(softc, "\033[2~");
		break;
	case 0x53:
		pckbd_emit(softc, "\033[3~");
		break;
	}
}

static void pckbd_function(struct pckbd_softc* softc, int code, int released) {
	static const char* const functions[] = {
	    "\033OP",	/* F1 */
	    "\033OQ",	/* F2 */
	    "\033OR",	/* F3 */
	    "\033OS",	/* F4 */
	    "\033[15~", /* F5 */
	    "\033[17~", /* F6 */
	    "\033[18~", /* F7 */
	    "\033[19~", /* F8 */
	    "\033[20~", /* F9 */
	    "\033[21~", /* F10 */
	    "\033[23~", /* F11 */
	    "\033[24~", /* F12 */
	};
	int index;

	if(released) return;

	if(code >= 0x3b && code <= 0x44) {
		index = code - 0x3b;
	} else if(code == 0x57) {
		index = 10;
	} else if(code == 0x58) {
		index = 11;
	} else {
		return;
	}

	pckbd_emit(softc, functions[index]);
}

static void pckbd_key(struct pckbd_softc* softc, int code, int extended, int released);

static void pckbd_input_set1(struct pckbd_softc* softc, unsigned char data) {
	int code;
	int extended;
	int released;

	if(softc->state.e1 != 0) {
		softc->state.e1--;
		return;
	}

	if(data == 0xe0) {
		softc->state.extended = 1;
		return;
	}

	if(data == 0xe1) {
		softc->state.extended = 0;
		softc->state.e1	      = 5;
		return;
	}

	/* Keyboard responses, not key events. */
	if(data == PCKBD_KBD_ACK || data == PCKBD_KBD_RESEND || data == 0xfc || data == 0xfd || data == 0xee || data == 0x00 ||
	   data == 0xff) {
		softc->state.extended = 0;
		return;
	}

	extended = softc->state.extended;
	released = (data & 0x80) != 0;
	code	 = data & 0x7f;

	softc->state.extended = 0;

	pckbd_key(softc, code, extended, released);
}

static void pckbd_key(struct pckbd_softc* softc, int code, int extended, int released) {
	switch(code) {
	case 0x2a: /* Left Shift */
		if(extended) return;

		pckbd_modifier_key(softc, &softc->state.lshift, released);
		return;

	case 0x36: /* Right Shift (E0 2A/36 are the fake shifts of Print Screen) */
		if(extended) return;

		pckbd_modifier_key(softc, &softc->state.rshift, released);
		return;

	case 0x1d: /* Control */
		pckbd_modifier_key(softc, extended ? &softc->state.rctrl : &softc->state.lctrl, released);
		return;

	case 0x38: /* Alt */
		pckbd_modifier_key(softc, extended ? &softc->state.ralt : &softc->state.lalt, released);
		return;

	case 0x3a: /* Caps Lock */
		pckbd_toggle(&softc->state.caps, &softc->state.caps_down, released);
		return;

	case 0x45: /* Num Lock */
		pckbd_toggle(&softc->state.num, &softc->state.num_down, released);
		return;

	case 0x46: /* Scroll Lock */
		return;
	}

	if(extended) {
		pckbd_extended(softc, code, released);
		return;
	}

	if(code >= 0x3b && code <= 0x44) {
		pckbd_function(softc, code, released);
		return;
	}

	if(code == 0x57 || code == 0x58) {
		pckbd_function(softc, code, released);
		return;
	}

	if(code >= 0x47 && code <= 0x53) {
		if(!released) pckbd_keypad(softc, code);
		return;
	}

	if(released) return;
	if(code >= 128) return;

	pckbd_character_key(softc, set1_keys[code]);
}

static void pckbd_input_set2(struct pckbd_softc* softc, unsigned char data) {
	int code;
	int extended;
	int released;

	/* Consume the E1 Pause/Break sequence. */
	if(softc->state.set2_e1 != 0) {
		switch(softc->state.set2_e1) {
		case 1:
			if(data == 0x14) {
				softc->state.set2_e1 = 2;
				return;
			}
			if(data == 0xf0) {
				softc->state.set2_e1 = 4;
				return;
			}
			break;
		case 2:
			if(data == 0x77) {
				softc->state.set2_e1 = 3;
				return;
			}
			break;
		case 4:
			if(data == 0x14) {
				softc->state.set2_e1 = 5;
				return;
			}
			break;
		case 5:
			if(data == 0xf0) {
				softc->state.set2_e1 = 6;
				return;
			}
			break;
		case 6:
			if(data == 0x77) {
				softc->state.set2_e1 = 0;
				return;
			}
			break;
		}

		softc->state.set2_e1 = 0;
	}

	if(data == 0xe1) {
		softc->state.set2_extended = 0;
		softc->state.set2_release  = 0;
		softc->state.set2_e1	   = 1;
		return;
	}

	/* Keyboard responses, not key events. */
	if(data == PCKBD_KBD_ACK || data == PCKBD_KBD_RESEND || data == 0xaa || data == 0x00 || data == 0xff) {
		softc->state.set2_extended = 0;
		softc->state.set2_release  = 0;
		return;
	}

	if(data == 0xe0) {
		softc->state.set2_extended = 1;
		return;
	}

	if(data == 0xf0) {
		softc->state.set2_release = 1;
		return;
	}

	extended = softc->state.set2_extended;
	released = softc->state.set2_release;

	softc->state.set2_extended = 0;
	softc->state.set2_release  = 0;

	if(extended) {
		if(data >= sizeof(set2_ext_keys)) return;

		code = set2_ext_keys[data];
		if(code == 0) return;

		if(code > 0x7f) code &= 0x7f;

		pckbd_key(softc, code, 1, released);
		return;
	}

	switch(data) {
	case 0x11: /* Left Alt */
		pckbd_modifier_key(softc, &softc->state.lalt, released);
		return;
	case 0x12: /* Left Shift */
		pckbd_modifier_key(softc, &softc->state.lshift, released);
		return;
	case 0x14: /* Left Ctrl */
		pckbd_modifier_key(softc, &softc->state.lctrl, released);
		return;
	case 0x58: /* Caps Lock */
		pckbd_toggle(&softc->state.caps, &softc->state.caps_down, released);
		return;
	case 0x59: /* Right Shift */
		pckbd_modifier_key(softc, &softc->state.rshift, released);
		return;
	case 0x77: /* Num Lock */
		pckbd_toggle(&softc->state.num, &softc->state.num_down, released);
		return;
	case 0x7e: /* Scroll Lock */
		return;

	case 0x05: /* F1 */
		pckbd_function(softc, 0x3b, released);
		return;
	case 0x06: /* F2 */
		pckbd_function(softc, 0x3c, released);
		return;
	case 0x04: /* F3 */
		pckbd_function(softc, 0x3d, released);
		return;
	case 0x0c: /* F4 */
		pckbd_function(softc, 0x3e, released);
		return;
	case 0x03: /* F5 */
		pckbd_function(softc, 0x3f, released);
		return;
	case 0x0b: /* F6 */
		pckbd_function(softc, 0x40, released);
		return;
	case 0x83: /* F7 */
		pckbd_function(softc, 0x41, released);
		return;
	case 0x0a: /* F8 */
		pckbd_function(softc, 0x42, released);
		return;
	case 0x01: /* F9 */
		pckbd_function(softc, 0x43, released);
		return;
	case 0x09: /* F10 */
		pckbd_function(softc, 0x44, released);
		return;
	case 0x78: /* F11 */
		pckbd_function(softc, 0x57, released);
		return;
	case 0x07: /* F12 */
		pckbd_function(softc, 0x58, released);
		return;

	case 0x69: /* Keypad 1 */
		if(!released) pckbd_keypad(softc, 0x4f);
		return;
	case 0x72: /* Keypad 2 */
		if(!released) pckbd_keypad(softc, 0x50);
		return;
	case 0x7a: /* Keypad 3 */
		if(!released) pckbd_keypad(softc, 0x51);
		return;
	case 0x6b: /* Keypad 4 */
		if(!released) pckbd_keypad(softc, 0x4b);
		return;
	case 0x73: /* Keypad 5 */
		if(!released) pckbd_keypad(softc, 0x4c);
		return;
	case 0x74: /* Keypad 6 */
		if(!released) pckbd_keypad(softc, 0x4d);
		return;
	case 0x6c: /* Keypad 7 */
		if(!released) pckbd_keypad(softc, 0x47);
		return;
	case 0x75: /* Keypad 8 */
		if(!released) pckbd_keypad(softc, 0x48);
		return;
	case 0x7d: /* Keypad 9 */
		if(!released) pckbd_keypad(softc, 0x49);
		return;
	case 0x70: /* Keypad 0 */
		if(!released) pckbd_keypad(softc, 0x52);
		return;
	case 0x71: /* Keypad . */
		if(!released) pckbd_keypad(softc, 0x53);
		return;
	case 0x79: /* Keypad + */
		if(!released) pckbd_keypad(softc, 0x4e);
		return;
	case 0x7b: /* Keypad - */
		if(!released) pckbd_keypad(softc, 0x4a);
		return;
	}

	if(!released && data < sizeof(set2_keys) / sizeof(set2_keys[0])) {
		pckbd_character_key(softc, set2_keys[data]);
	}
}

static void pckbd_kbd_input(struct pckbd_softc* softc, unsigned char data) {
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&softc->kbd_lock);

	if(softc->kbd_count < sizeof(softc->kbd_queue)) {
		softc->kbd_queue[softc->kbd_tail] = data;
		softc->kbd_tail			  = (softc->kbd_tail + 1) % sizeof(softc->kbd_queue);
		softc->kbd_count++;
	}

	spinlock_unlock_irqrestore(&softc->kbd_lock, irq);

	waiter_wakeup(&softc->kbd_rwait);
	selwakeup(&softc->kbd_sel);
}

static void pckbd_input(struct pckbd_softc* softc, unsigned char data) {
	if(softc->kbd_open) pckbd_kbd_input(softc, data);

	if(softc->scancode_set == 2) {
		pckbd_input_set2(softc, data);
	} else {
		pckbd_input_set1(softc, data);
	}
}

static void pckbd_aux_input(struct pckbd_softc* softc, unsigned char data) {
	intr_flags_t irq;

	irq = spinlock_lock_irqsave(&softc->aux_lock);

	if(softc->aux_count < sizeof(softc->aux_queue)) {
		softc->aux_queue[softc->aux_tail] = data;
		softc->aux_tail			  = (softc->aux_tail + 1) % sizeof(softc->aux_queue);
		softc->aux_count++;
	}

	spinlock_unlock_irqrestore(&softc->aux_lock, irq);

	waiter_wakeup(&softc->aux_rwait);
	selwakeup(&softc->aux_sel);
}

static void pckbd_intr(unsigned int vector, struct iregs* iregs, void* arg) {
	struct pckbd_softc* softc = ((struct device*)arg)->softc;
	unsigned char	    status;
	unsigned char	    data;
	int		    i;

	(void)vector;
	(void)iregs;

	for(i = 0; i < 32; i++) {
		status = inb(softc->command_port);

		if(!(status & PCKBD_STATUS_OBF)) break;

		data = inb(softc->data_port);

		if(status & (PCKBD_STATUS_TIMEOUT | PCKBD_STATUS_PARITY)) continue;

		if(status & PCKBD_STATUS_AUX) {
			pckbd_aux_input(softc, data);
		} else {
			pckbd_input(softc, data);
		}
	}
}

static struct pckbd_softc* pckbd_from_dev(dev_t dev) {
	struct device* device = cdev_lookup_device(dev);

	if(device == NULL) return NULL;

	return device->softc;
}

static int pckbd_aux_open(dev_t dev, int flags, int mode) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	intr_flags_t	    irq;

	(void)flags;
	(void)mode;

	if(softc == NULL) return ENXIO;

	irq = spinlock_lock_irqsave(&softc->aux_lock);

	if(softc->aux_open != 0) {
		spinlock_unlock_irqrestore(&softc->aux_lock, irq);
		return EBUSY;
	}

	softc->aux_open	 = 1;
	softc->aux_head	 = 0;
	softc->aux_tail	 = 0;
	softc->aux_count = 0;

	spinlock_unlock_irqrestore(&softc->aux_lock, irq);

	return 0;
}

static int pckbd_aux_close(dev_t dev, int flags, int mode) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	intr_flags_t	    irq;

	(void)flags;
	(void)mode;

	if(softc == NULL) return ENXIO;

	irq		= spinlock_lock_irqsave(&softc->aux_lock);
	softc->aux_open = 0;
	spinlock_unlock_irqrestore(&softc->aux_lock, irq);

	return 0;
}

static int pckbd_aux_read(dev_t dev, struct uio* uio, int flags) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	unsigned char	    buf[256];
	intr_flags_t	    irq;
	size_t		    n;
	size_t		    i;

	if(softc == NULL) return ENXIO;

	irq = spinlock_lock_irqsave(&softc->aux_lock);

	while(softc->aux_count == 0) {
		if(flags & O_NONBLOCK) {
			spinlock_unlock_irqrestore(&softc->aux_lock, irq);
			return EWOULDBLOCK;
		}

		waiter_sleep(&softc->aux_rwait, &softc->aux_lock, irq);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&softc->aux_lock, irq);
			return EINTR;
		}
	}

	n = uio->uio_resid;
	if(n > softc->aux_count) n = softc->aux_count;
	if(n > sizeof(buf)) n = sizeof(buf);

	for(i = 0; i < n; i++) {
		buf[i]		= softc->aux_queue[softc->aux_head];
		softc->aux_head = (softc->aux_head + 1) % sizeof(softc->aux_queue);
		softc->aux_count--;
	}

	spinlock_unlock_irqrestore(&softc->aux_lock, irq);

	return uiomove(buf, n, uio);
}

static int pckbd_aux_write(dev_t dev, struct uio* uio, int flags) {
	(void)dev;
	(void)uio;
	(void)flags;

	return EINVAL;
}

static int pckbd_aux_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);

	(void)flags;

	if(softc == NULL) return ENXIO;

	if(cmd == FIONREAD) {
		*(int*)data = (int)softc->aux_count;
		return 0;
	}

	return ENOTTY;
}

static int pckbd_aux_poll(dev_t dev, int events) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	int		    ready = 0;

	if(softc == NULL) return events;

	if((events & SEL_READ) && softc->aux_count > 0) ready |= SEL_READ;
	if(events & SEL_WRITE) ready |= SEL_WRITE;

	return ready;
}

static struct selinfo* pckbd_aux_selinfo(dev_t dev, int write) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);

	if(softc == NULL || write) return NULL;

	return &softc->aux_sel;
}

static struct cdevsw pckbd_aux_cdevsw = {
    pckbd_aux_open,
    pckbd_aux_close,
    pckbd_aux_read,
    pckbd_aux_write,
    pckbd_aux_ioctl,
    pckbd_aux_poll,
    pckbd_aux_selinfo};

static int pckbd_kbd_open(dev_t dev, int flags, int mode) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	intr_flags_t	    irq;

	(void)flags;
	(void)mode;

	if(softc == NULL) return ENXIO;

	irq = spinlock_lock_irqsave(&softc->kbd_lock);

	if(softc->kbd_open != 0) {
		spinlock_unlock_irqrestore(&softc->kbd_lock, irq);
		return EBUSY;
	}

	softc->kbd_open	 = 1;
	softc->kbd_head	 = 0;
	softc->kbd_tail	 = 0;
	softc->kbd_count = 0;

	spinlock_unlock_irqrestore(&softc->kbd_lock, irq);

	return 0;
}

static int pckbd_kbd_close(dev_t dev, int flags, int mode) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	intr_flags_t	    irq;

	(void)flags;
	(void)mode;

	if(softc == NULL) return ENXIO;

	irq		= spinlock_lock_irqsave(&softc->kbd_lock);
	softc->kbd_open = 0;
	spinlock_unlock_irqrestore(&softc->kbd_lock, irq);

	return 0;
}

static int pckbd_kbd_read(dev_t dev, struct uio* uio, int flags) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	unsigned char	    buf[256];
	intr_flags_t	    irq;
	size_t		    n;
	size_t		    i;

	if(softc == NULL) return ENXIO;

	irq = spinlock_lock_irqsave(&softc->kbd_lock);

	while(softc->kbd_count == 0) {
		if(flags & O_NONBLOCK) {
			spinlock_unlock_irqrestore(&softc->kbd_lock, irq);
			return EWOULDBLOCK;
		}

		waiter_sleep(&softc->kbd_rwait, &softc->kbd_lock, irq);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&softc->kbd_lock, irq);
			return EINTR;
		}
	}

	n = uio->uio_resid;
	if(n > softc->kbd_count) n = softc->kbd_count;
	if(n > sizeof(buf)) n = sizeof(buf);

	for(i = 0; i < n; i++) {
		buf[i]		= softc->kbd_queue[softc->kbd_head];
		softc->kbd_head = (softc->kbd_head + 1) % sizeof(softc->kbd_queue);
		softc->kbd_count--;
	}

	spinlock_unlock_irqrestore(&softc->kbd_lock, irq);

	return uiomove(buf, n, uio);
}

static int pckbd_kbd_write(dev_t dev, struct uio* uio, int flags) {
	(void)dev;
	(void)uio;
	(void)flags;

	return EINVAL;
}

static int pckbd_kbd_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);

	(void)flags;

	if(softc == NULL) return ENXIO;

	if(cmd == FIONREAD) {
		*(int*)data = (int)softc->kbd_count;
		return 0;
	}

	return ENOTTY;
}

static int pckbd_kbd_poll(dev_t dev, int events) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);
	int		    ready = 0;

	if(softc == NULL) return events;

	if((events & SEL_READ) && softc->kbd_count > 0) ready |= SEL_READ;
	if(events & SEL_WRITE) ready |= SEL_WRITE;

	return ready;
}

static struct selinfo* pckbd_kbd_selinfo(dev_t dev, int write) {
	struct pckbd_softc* softc = pckbd_from_dev(dev);

	if(softc == NULL || write) return NULL;

	return &softc->kbd_sel;
}

static struct cdevsw pckbd_kbd_cdevsw = {
    pckbd_kbd_open,
    pckbd_kbd_close,
    pckbd_kbd_read,
    pckbd_kbd_write,
    pckbd_kbd_ioctl,
    pckbd_kbd_poll,
    pckbd_kbd_selinfo};

static int pckbd_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int pckbd_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct pckbd_softc* softc;
	paddr_t		    port = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_PORT], PCKBD_DATA);
	paddr_t		    irq	 = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_IRQ], 1);
	int		    vector;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	softc->data_port    = port;
	softc->command_port = port + (PCKBD_COMMAND - PCKBD_DATA);

	/* No controller here. */
	if(inb(softc->command_port) == 0xff) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	vector = _intr_vector(irq);
	if(vector < 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	softc->vector = vector;

	vector = _intr_vector(12);
	if(vector < 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	softc->aux_vector = vector;

	spinlock_init(&softc->aux_lock);
	waiter_init(&softc->aux_rwait);
	softc->aux_sel.proc = NULL;
	spinlock_init(&softc->kbd_lock);
	waiter_init(&softc->kbd_rwait);
	softc->kbd_sel.proc = NULL;

	pckbd_init(softc);

	if(softc->aux_present) {
		cdev_register(CDEV_MAJOR_PSAUX, &pckbd_aux_cdevsw);
		cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_PSAUX, 0), self, "psaux");
	}
	cdev_register(CDEV_MAJOR_PCKBD, &pckbd_kbd_cdevsw);
	cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_PCKBD, 0), self, "pckbd");

	return 0;
}

static void pckbd_enable_ints(struct device* self) {
	struct pckbd_softc* softc = self->softc;

	intr_register(softc->vector, pckbd_intr, self);
	intr_enable(softc->vector);
	intr_register(softc->aux_vector, pckbd_intr, self);
	intr_enable(softc->aux_vector);
}

static void pckbd_detach(struct device* self) {
	struct pckbd_softc* softc = self->softc;

	if(softc == NULL) return;

	intr_disable(softc->vector);
	intr_unregister(softc->vector);
	intr_disable(softc->aux_vector);
	intr_unregister(softc->aux_vector);

	if(softc->aux_present)
		cdev_unregister_device(DEVICE_MAKE(CDEV_MAJOR_PSAUX, 0));
	cdev_unregister_device(DEVICE_MAKE(CDEV_MAJOR_PCKBD, 0));

	pckbd_write_command(softc, PCKBD_CMD_DISABLE_AUX);
	pckbd_write_command(softc, PCKBD_CMD_DISABLE_KBD);

	free(softc);
	self->softc = NULL;
}

struct device_driver pckbd_driver = {
    "pckbd",
    pckbd_match,
    pckbd_attach,
    pckbd_enable_ints,
    pckbd_detach,
    NULL};
