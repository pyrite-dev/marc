#include <sys/device.h>
#include <sys/interrupt.h>
#include <sys/cons.h>
#include <sys/ttydev.h>
#include <sys/cdev.h>
#include <sys/major.h>
#include <sys/errno.h>
#include <sys/fcntl.h>
#include <sys/ioctl.h>
#include <sys/proc.h>
#include <sys/select.h>
#include <sys/spinlock.h>
#include <sys/uio.h>
#include <sys/waiter.h>

#include <machine/mac_machine.h>

#include "../../../dev/via.h"
#include "akbd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ADB_TALK_R0	0x2c /* address 2, talk register 0 */
#define ADB_MOUSE_R0	0x3c /* address 3, talk register 0 */
#define ADB_ST_MASK	0x30
#define ADB_CTLR_IRQ	0x08
#define ADB_PACKET_TIP	0x20
#define ADB_PACKET_ACK	0x10
#define ADB_PACKET_REQ	0x08
#define ADB_PACKET_WAIT 100000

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
	unsigned char target;
	unsigned char autopoll_target;
	unsigned char queued_target;
	unsigned char reply[4];
	int	      reply_len;

	spinlock_t     mouse_lock;
	waiter_t       mouse_rwait;
	struct selinfo mouse_sel;
	unsigned char  mouse_queue[128];
	unsigned int   mouse_head;
	unsigned int   mouse_tail;
	unsigned int   mouse_count;
	int	       mouse_open;
	unsigned char  mouse_last[2];
	int	       mouse_last_valid;

	spinlock_t     kbd_lock;
	waiter_t       kbd_rwait;
	struct selinfo kbd_sel;
	unsigned char  kbd_queue[256];
	unsigned int   kbd_head;
	unsigned int   kbd_tail;
	unsigned int   kbd_count;
	int	       kbd_open;
};

static void adb_start(struct adb_softc* softc);

static void adb_delay(void) {
	volatile unsigned int i;

	for(i = 0; i < 300; i++);
}

static void adb_kbd_input(struct adb_softc* softc, unsigned char data) {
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

static void adb_key(struct adb_softc* softc, unsigned char response) {
	int	    c;
	int	    code;
	int	    down;
	struct tty* tty = ttydev_console();

	if(softc->kbd_open) {
		if(response != 0xff) adb_kbd_input(softc, response);
		return;
	}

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

static void adb_mouse(struct adb_softc* softc) {
	intr_flags_t irq;
	int	     i;
	int	     queued = 0;

	if(softc->reply_len < 2) return;
	if(softc->reply[0] == 0xff && softc->reply[1] == 0xff) return;

	irq = spinlock_lock_irqsave(&softc->mouse_lock);

	if(softc->mouse_last_valid && softc->mouse_last[0] == softc->reply[0] && softc->mouse_last[1] == softc->reply[1]) {
		spinlock_unlock_irqrestore(&softc->mouse_lock, irq);
		return;
	}

	softc->mouse_last[0]	= softc->reply[0];
	softc->mouse_last[1]	= softc->reply[1];
	softc->mouse_last_valid = 1;

	for(i = 0; i < 2; i++) {
		if(softc->mouse_count >= sizeof(softc->mouse_queue)) break;

		softc->mouse_queue[softc->mouse_tail] = softc->reply[i];
		softc->mouse_tail		      = (softc->mouse_tail + 1) % sizeof(softc->mouse_queue);
		softc->mouse_count++;
		queued = 1;
	}

	spinlock_unlock_irqrestore(&softc->mouse_lock, irq);

	if(!queued) return;

	waiter_wakeup(&softc->mouse_rwait);
	selwakeup(&softc->mouse_sel);
}

static void adb_process_reply(struct adb_softc* softc) {
	int i;

	if(softc->target == ADB_MOUSE_R0) {
		adb_mouse(softc);
	} else {
		for(i = 0; i < softc->reply_len; i++) adb_key(softc, softc->reply[i]);
	}

	softc->reply_len = 0;
}

static int adb_packet_wait(struct adb_softc* softc) {
	int i;

	for(i = 0; i < ADB_PACKET_WAIT; i++) {
		if(via_read(softc->via, VIA_IFR) & VIA_INT_KBRDY) {
			via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);
			return 0;
		}
	}

	return -1;
}

static void adb_packet_set_shift(struct adb_softc* softc, int output) {
	unsigned char acr = via_read(softc->via, VIA_ACR);

	acr = (acr & ~0x1c) | 0x0c;
	if(output) acr |= 0x10;
	via_write(softc->via, VIA_ACR, acr);
}

static void adb_packet_idle(struct adb_softc* softc) {
	unsigned char orb;

	adb_packet_set_shift(softc, 0);
	orb = via_read(softc->via, VIA_ORB);
	if(mac68k_machine.adb == MAC68K_ADB_EGRET)
		orb &= ~ADB_ST_MASK;
	else
		orb |= ADB_ST_MASK;
	via_write(softc->via, VIA_ORB, orb);
	(void)via_read(softc->via, VIA_SR);
	via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);
}

static void adb_packet_poll(struct adb_softc* softc) {
	unsigned char packet[16];
	unsigned char orb;
	unsigned char reply[16];
	int	      i;
	int	      count  = 0;
	int	      failed = 0;

	softc->reply_len = 0;
	packet[0]	 = 0;
	packet[1]	 = (unsigned char)softc->target;

	adb_packet_set_shift(softc, 1);
	orb = via_read(softc->via, VIA_ORB);

	if(mac68k_machine.adb == MAC68K_ADB_EGRET) {
		orb &= ~ADB_ST_MASK;
		via_write(softc->via, VIA_ORB, orb);
		for(i = 0; i < 2; i++) {
			via_write(softc->via, VIA_SR, packet[i]);
			if(i == 0) {
				orb |= ADB_PACKET_TIP;
				via_write(softc->via, VIA_ORB, orb);
			}
			orb |= ADB_PACKET_ACK;
			via_write(softc->via, VIA_ORB, orb);
			if(adb_packet_wait(softc) != 0) {
				failed = 1;
				break;
			}
			(void)via_read(softc->via, VIA_SR);
			if(i == 0) {
				orb &= ~ADB_PACKET_ACK;
				via_write(softc->via, VIA_ORB, orb);
			}
		}

		if(!failed) {
			orb &= ~ADB_PACKET_TIP;
			via_write(softc->via, VIA_ORB, orb);
			adb_packet_set_shift(softc, 0);
			if(adb_packet_wait(softc) != 0) {
				failed = 1;
			} else {
				(void)via_read(softc->via, VIA_SR);
				orb |= ADB_PACKET_ACK;
				via_write(softc->via, VIA_ORB, orb);
				orb |= ADB_PACKET_TIP;
				via_write(softc->via, VIA_ORB, orb);

				for(i = 0; i < (int)sizeof(reply); i++) {
					if(adb_packet_wait(softc) != 0) {
						failed = 1;
						break;
					}
					reply[count++] = via_read(softc->via, VIA_SR);
					if(via_read(softc->via, VIA_ORB) & ADB_PACKET_REQ) break;

					orb &= ~ADB_PACKET_ACK;
					via_write(softc->via, VIA_ORB, orb);
					orb |= ADB_PACKET_ACK;
					via_write(softc->via, VIA_ORB, orb);
				}
			}
		}
	} else {
		orb |= ADB_ST_MASK;
		via_write(softc->via, VIA_ORB, orb);
		for(i = 0; i < 2; i++) {
			via_write(softc->via, VIA_SR, packet[i]);
			if(i == 0)
				orb &= ~ADB_PACKET_TIP;
			else
				orb ^= ADB_PACKET_ACK;
			via_write(softc->via, VIA_ORB, orb);
			if(adb_packet_wait(softc) != 0) {
				failed = 1;
				break;
			}
			(void)via_read(softc->via, VIA_SR);
		}

		if(!failed) {
			adb_packet_set_shift(softc, 0);
			orb |= ADB_PACKET_TIP;
			via_write(softc->via, VIA_ORB, orb);
			if(adb_packet_wait(softc) != 0) {
				failed = 1;
			} else {
				(void)via_read(softc->via, VIA_SR);
				orb &= ~ADB_PACKET_TIP;
				via_write(softc->via, VIA_ORB, orb);
				for(i = 0; i < (int)sizeof(reply); i++) {
					if(adb_packet_wait(softc) != 0) {
						failed = 1;
						break;
					}
					reply[count++] = via_read(softc->via, VIA_SR);
					if(via_read(softc->via, VIA_ORB) & ADB_PACKET_REQ) break;

					orb ^= ADB_PACKET_ACK;
					via_write(softc->via, VIA_ORB, orb);
				}
			}
		}
	}

	adb_packet_idle(softc);
	if(failed || count < 3 || reply[0] != 0 || reply[1] != 0 ||
	   reply[2] != (unsigned char)softc->target)
		return;

	softc->reply_len = count - 3;
	if(softc->reply_len > (int)sizeof(softc->reply))
		softc->reply_len = sizeof(softc->reply);
	memcpy(softc->reply, reply + 3, softc->reply_len);
	adb_process_reply(softc);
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

	if(softc->queued_target != 0) {
		softc->target	     = softc->queued_target;
		softc->queued_target = 0;
		adb_start(softc);
	}
}

static void adb_start(struct adb_softc* softc) {
	unsigned char acr = via_read(softc->via, VIA_ACR);

	via_write(softc->via, VIA_IFR, VIA_INT_KBRDY);
	via_write(softc->via, VIA_ACR, acr | 0x10);
	via_write(softc->via, VIA_SR, softc->target);
	via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x00);

	softc->poll_state = ADB_SEND;
	softc->timeout	  = 0;
	softc->reply_len  = 0;
}

static void adb_irq(void* arg, unsigned char ifr) {
	struct adb_softc* softc = arg;
	unsigned char	  x;
	unsigned char	  status;

	if(mac68k_machine.adb == MAC68K_ADB_EGRET ||
	   mac68k_machine.adb == MAC68K_ADB_CUDA)
		return;

	if(!(ifr & VIA_INT_KBRDY)) return;

	adb_delay();
	status = via_read(softc->via, VIA_ORB) & (ADB_ST_MASK | ADB_CTLR_IRQ);

	if(softc->poll_state == ADB_SEND) {
		/* The command byte has been clocked in.  Switch the shifter
		   around and go to state 1, which tells the transceiver to
		   run the Talk and clock the first reply byte out. */
		x = via_read(softc->via, VIA_SR);

		/*
		 * A pending autopoll Report makes the transceiver refuse the
		 * command: it answers 0xff with PB3 asserted.  The Report is
		 * for the device of the last completed Talk.
		 */
		if(!(status & ADB_CTLR_IRQ) && x == 0xff && softc->autopoll_target != 0) softc->target = softc->autopoll_target;
		via_write(softc->via, VIA_ACR, (via_read(softc->via, VIA_ACR) & ~0x10) | 0x0c);
		via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x10);
		softc->timeout	  = 0;
		softc->reply_len  = 0;
		softc->poll_state = ADB_FIRST;
		return;
	}

	x = via_read(softc->via, VIA_SR);

	switch(softc->poll_state) {
	case ADB_IDLE:
		/* An autopoll report starts with a copy of the Talk command. */
		if(x == ADB_TALK_R0 || x == ADB_MOUSE_R0) {
			softc->target = x;
			via_write(softc->via, VIA_ORB, (via_read(softc->via, VIA_ORB) & ~ADB_ST_MASK) | 0x10);
			softc->timeout	  = 0;
			softc->reply_len  = 0;
			softc->poll_state = ADB_FIRST;
		}
		break;

	case ADB_FIRST:
		softc->timeout			 = 0;
		softc->autopoll_target		 = softc->target;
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

	if(mac68k_machine.adb == MAC68K_ADB_EGRET ||
	   mac68k_machine.adb == MAC68K_ADB_CUDA) {
		softc->target = (softc->ticks & 3) == 0 ? ADB_MOUSE_R0 : ADB_TALK_R0;
		adb_packet_poll(softc);
		return;
	}

	if(softc->poll_state == ADB_IDLE) {
		if((softc->ticks & 3) == 0) {
			softc->target	     = softc->autopoll_target != 0 ? softc->autopoll_target : ADB_TALK_R0;
			softc->queued_target = softc->target == ADB_TALK_R0 ? ADB_MOUSE_R0 : ADB_TALK_R0;
			adb_start(softc);
		}
	} else if(++softc->timeout > 20) {
		adb_process_reply(softc);
		adb_idle(softc);
	}
}

static const struct via_intr_ops adb_intr_ops = {
    adb_irq,
    adb_tick,
};

static struct adb_softc* adb_from_dev(dev_t dev) {
	struct device* device = cdev_lookup_device(dev);

	if(device == NULL) return NULL;

	return device->softc;
}

static int adb_mouse_open(dev_t dev, int flags, int mode) {
	struct adb_softc* softc = adb_from_dev(dev);
	intr_flags_t	  irq;

	(void)flags;
	(void)mode;

	if(softc == NULL) return ENXIO;

	irq = spinlock_lock_irqsave(&softc->mouse_lock);

	if(softc->mouse_open != 0) {
		spinlock_unlock_irqrestore(&softc->mouse_lock, irq);
		return EBUSY;
	}

	softc->mouse_open	= 1;
	softc->mouse_head	= 0;
	softc->mouse_tail	= 0;
	softc->mouse_count	= 0;
	softc->mouse_last_valid = 0;

	spinlock_unlock_irqrestore(&softc->mouse_lock, irq);

	return 0;
}

static int adb_mouse_close(dev_t dev, int flags, int mode) {
	struct adb_softc* softc = adb_from_dev(dev);
	intr_flags_t	  irq;

	(void)flags;
	(void)mode;

	if(softc == NULL) return ENXIO;

	irq		  = spinlock_lock_irqsave(&softc->mouse_lock);
	softc->mouse_open = 0;
	spinlock_unlock_irqrestore(&softc->mouse_lock, irq);

	return 0;
}

static int adb_mouse_read(dev_t dev, struct uio* uio, int flags) {
	struct adb_softc* softc = adb_from_dev(dev);
	unsigned char	  buf[128];
	intr_flags_t	  irq;
	size_t		  n;
	size_t		  i;

	if(softc == NULL) return ENXIO;

	irq = spinlock_lock_irqsave(&softc->mouse_lock);

	while(softc->mouse_count == 0) {
		if(flags & O_NONBLOCK) {
			spinlock_unlock_irqrestore(&softc->mouse_lock, irq);
			return EWOULDBLOCK;
		}

		waiter_sleep(&softc->mouse_rwait, &softc->mouse_lock, irq);

		if(signal_pending_eintr(proc_current())) {
			spinlock_unlock_irqrestore(&softc->mouse_lock, irq);
			return EINTR;
		}
	}

	n = uio->uio_resid;
	if(n > softc->mouse_count) n = softc->mouse_count;
	if(n > sizeof(buf)) n = sizeof(buf);

	for(i = 0; i < n; i++) {
		buf[i]		  = softc->mouse_queue[softc->mouse_head];
		softc->mouse_head = (softc->mouse_head + 1) % sizeof(softc->mouse_queue);
		softc->mouse_count--;
	}

	spinlock_unlock_irqrestore(&softc->mouse_lock, irq);

	return uiomove(buf, n, uio);
}

static int adb_mouse_write(dev_t dev, struct uio* uio, int flags) {
	(void)dev;
	(void)uio;
	(void)flags;

	return EINVAL;
}

static int adb_mouse_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct adb_softc* softc = adb_from_dev(dev);

	(void)flags;

	if(softc == NULL) return ENXIO;

	if(cmd == FIONREAD) {
		*(int*)data = (int)softc->mouse_count;
		return 0;
	}

	return ENOTTY;
}

static int adb_mouse_poll(dev_t dev, int events) {
	struct adb_softc* softc = adb_from_dev(dev);
	int		  ready = 0;

	if(softc == NULL) return events;

	if((events & SEL_READ) && softc->mouse_count > 0) ready |= SEL_READ;
	if(events & SEL_WRITE) ready |= SEL_WRITE;

	return ready;
}

static struct selinfo* adb_mouse_selinfo(dev_t dev, int write) {
	struct adb_softc* softc = adb_from_dev(dev);

	if(softc == NULL || write) return NULL;

	return &softc->mouse_sel;
}

static struct cdevsw adb_mouse_cdevsw = {
    adb_mouse_open,
    adb_mouse_close,
    adb_mouse_read,
    adb_mouse_write,
    adb_mouse_ioctl,
    adb_mouse_poll,
    adb_mouse_selinfo};

static int adb_kbd_open(dev_t dev, int flags, int mode) {
	struct adb_softc* softc = adb_from_dev(dev);
	intr_flags_t	  irq;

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

static int adb_kbd_close(dev_t dev, int flags, int mode) {
	struct adb_softc* softc = adb_from_dev(dev);
	intr_flags_t	  irq;

	(void)flags;
	(void)mode;

	if(softc == NULL) return ENXIO;

	irq		= spinlock_lock_irqsave(&softc->kbd_lock);
	softc->kbd_open = 0;
	spinlock_unlock_irqrestore(&softc->kbd_lock, irq);

	return 0;
}

static int adb_kbd_read(dev_t dev, struct uio* uio, int flags) {
	struct adb_softc* softc = adb_from_dev(dev);
	unsigned char	  buf[256];
	intr_flags_t	  irq;
	size_t		  n;
	size_t		  i;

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

static int adb_kbd_write(dev_t dev, struct uio* uio, int flags) {
	(void)dev;
	(void)uio;
	(void)flags;

	return EINVAL;
}

static int adb_kbd_ioctl(dev_t dev, unsigned long cmd, void* data, int flags) {
	struct adb_softc* softc = adb_from_dev(dev);

	(void)flags;

	if(softc == NULL) return ENXIO;

	if(cmd == FIONREAD) {
		*(int*)data = (int)softc->kbd_count;
		return 0;
	}

	return ENOTTY;
}

static int adb_kbd_poll(dev_t dev, int events) {
	struct adb_softc* softc = adb_from_dev(dev);
	int		  ready = 0;

	if(softc == NULL) return events;

	if((events & SEL_READ) && softc->kbd_count > 0) ready |= SEL_READ;
	if(events & SEL_WRITE) ready |= SEL_WRITE;

	return ready;
}

static struct selinfo* adb_kbd_selinfo(dev_t dev, int write) {
	struct adb_softc* softc = adb_from_dev(dev);

	if(softc == NULL || write) return NULL;

	return &softc->kbd_sel;
}

static struct cdevsw adb_kbd_cdevsw = {
    adb_kbd_open,
    adb_kbd_close,
    adb_kbd_read,
    adb_kbd_write,
    adb_kbd_ioctl,
    adb_kbd_poll,
    adb_kbd_selinfo};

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

	spinlock_init(&softc->mouse_lock);
	waiter_init(&softc->mouse_rwait);
	softc->mouse_sel.proc = NULL;

	spinlock_init(&softc->kbd_lock);
	waiter_init(&softc->kbd_rwait);
	softc->kbd_sel.proc = NULL;

	via_write(parent, VIA_DDRB, (via_read(parent, VIA_DDRB) | ADB_ST_MASK) & ~ADB_CTLR_IRQ);
	if(mac68k_machine.adb == MAC68K_ADB_EGRET)
		via_write(parent, VIA_ORB, via_read(parent, VIA_ORB) & ~ADB_ST_MASK);
	else
		via_write(parent, VIA_ORB, via_read(parent, VIA_ORB) | ADB_ST_MASK);

	acr = via_read(parent, VIA_ACR);
	via_write(parent, VIA_ACR, (acr & ~0x1c) | 0x0c);
	(void)via_read(parent, VIA_SR);
	via_write(parent, VIA_IFR, VIA_INT_KBRDY);

	if(mac68k_machine.adb == MAC68K_ADB_DIRECT)
		adb_bus_reset(softc);

	if(via_intr_register(parent, &adb_intr_ops, softc) != 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}

	cdev_register(CDEV_MAJOR_ADBMOUSE, &adb_mouse_cdevsw);
	cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_ADBMOUSE, 0), self, "adbmouse");
	cdev_register(CDEV_MAJOR_ADBKBD, &adb_kbd_cdevsw);
	cdev_register_device(DEVICE_MAKE(CDEV_MAJOR_ADBKBD, 0), self, "adbkbd");

	return 0;
}

static void adb_detach(struct device* self) {
	struct adb_softc* softc = self->softc;

	if(softc == NULL) return;

	cdev_unregister_device(DEVICE_MAKE(CDEV_MAJOR_ADBMOUSE, 0));
	cdev_unregister_device(DEVICE_MAKE(CDEV_MAJOR_ADBKBD, 0));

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
