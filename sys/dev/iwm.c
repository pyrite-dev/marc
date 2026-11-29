#include <sys/device.h>
#include <sys/bus.h>

#include <machine/mac_hw.h>

#include "iwm.h"
#include "via.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void iwm_delay(void) {
	volatile int i;

	for(i = 0; i < 16; i++);
}

static uint8_t iwm_read_reg(struct iwm_softc* softc, int reg) {
	return bus_space_read8(&softc->space, reg);
}

static void iwm_write_reg(struct iwm_softc* softc, int reg, uint8_t value) {
	bus_space_write8(&softc->space, reg, value);
	iwm_delay();
}

static void iwm_set_side(struct iwm_softc* softc, int side) {
	uint8_t ora;

	if(softc->side == side) return;

	ora = MAC_VIA(VIA_ORA);
	if(side)
		ora |= 0x20;
	else
		ora &= ~0x20;
	MAC_VIA(VIA_ORA) = ora;

	softc->side = side;
}

static void iwm_set_q(struct iwm_softc* softc, int q6, int q7) {
	if(!q7) iwm_write_reg(softc, IWM_Q7L, 0);
	if(!q6) iwm_write_reg(softc, IWM_Q6L, 0);
	if(q7) iwm_write_reg(softc, IWM_Q7H, 0);
	if(q6) iwm_write_reg(softc, IWM_Q6H, 0);
}

static void iwm_set_ca(struct iwm_softc* softc, int ca0, int ca1, int ca2) {
	iwm_write_reg(softc, ca0 ? IWM_PH0H : IWM_PH0L, 0);
	iwm_write_reg(softc, ca1 ? IWM_PH1H : IWM_PH1L, 0);
	iwm_write_reg(softc, ca2 ? IWM_PH2H : IWM_PH2L, 0);
}

static void iwm_write_drive_reg(struct iwm_softc* softc, int reg) {
	iwm_set_q(softc, 0, 0);
	iwm_set_side(softc, reg & 1);
	iwm_set_ca(softc, (reg >> 1) & 1, (reg >> 2) & 1, (reg >> 3) & 1);
	iwm_write_reg(softc, IWM_PH3L, 0);
	iwm_write_reg(softc, IWM_PH3H, 0);
}

static int iwm_read_status(struct iwm_softc* softc, int reg) {
	int	ca0 = (reg >> 1) & 1;
	int	ca1 = (reg >> 2) & 1;
	int	ca2 = (reg >> 3) & 1;
	uint8_t value;

	iwm_set_q(softc, 0, 0);
	iwm_set_side(softc, reg & 1);
	iwm_set_ca(softc, ca0, ca1, ca2);
	iwm_set_q(softc, 1, 0);

	value = iwm_read_reg(softc, ca0 ? IWM_PH0H : IWM_PH0L);

	iwm_set_q(softc, 0, 0);

	return (value & 0x80) ? 1 : 0;
}

static void iwm_select_drive_locked(struct iwm_softc* softc, int drive) {
	if(softc->drive == drive) return;

	iwm_write_reg(softc, drive ? IWM_EXT_DRIVE : IWM_INT_DRIVE, 0);
	softc->drive = drive;
}

static int iwm_wait_ready(struct iwm_softc* softc) {
	unsigned int i;

	for(i = 0; i < 2000000; i++) {
		if(!iwm_read_status(softc, IWM_DR_READY)) return 0;
	}

	return -1;
}

static int iwm_motor_on_locked(struct iwm_softc* softc, int drive) {
	if(softc->drives[drive].motor) return 0;

	iwm_write_drive_reg(softc, IWM_WR_MOTORON);
	softc->drives[drive].motor = 1;

	return iwm_wait_ready(softc);
}

static void iwm_motor_off_locked(struct iwm_softc* softc, int drive) {
	if(!softc->drives[drive].motor) return;

	iwm_write_drive_reg(softc, IWM_WR_MOTOROFF);
	softc->drives[drive].motor = 0;
}

static int iwm_step(struct iwm_softc* softc) {
	unsigned int i;

	iwm_write_drive_reg(softc, IWM_WR_TRACKSTEP);

	for(i = 0; i < 100000; i++) {
		if(iwm_read_status(softc, IWM_DR_STEP)) return 0;
	}

	return -1;
}

static int iwm_seek_locked(struct iwm_softc* softc, int drive, int track) {
	struct iwm_drive* dr = &softc->drives[drive];
	int		  i;

	if(dr->track < 0) {
		if(iwm_read_status(softc, IWM_DR_TKO)) {
			iwm_write_drive_reg(softc, IWM_WR_TRACKDN);

			for(i = 0; i < IWM_TRACKS + 8; i++) {
				if(iwm_step(softc) != 0) return -1;
			}
		}

		dr->track = 0;
	}

	while(dr->track > track) {
		iwm_write_drive_reg(softc, IWM_WR_TRACKDN);
		if(iwm_step(softc) != 0) return -1;
		dr->track--;
	}

	while(dr->track < track) {
		iwm_write_drive_reg(softc, IWM_WR_TRACKUP);
		if(iwm_step(softc) != 0) return -1;
		dr->track++;
	}

	return 0;
}

int iwm_disk_present(struct iwm_softc* softc, int drive) {
	int present;

	if(drive < 0 || drive > 1) return 0;

	mutex_lock(&softc->lock);
	iwm_select_drive_locked(softc, drive);
	present = !iwm_read_status(softc, IWM_DR_CISTN);
	mutex_unlock(&softc->lock);

	return present;
}

int iwm_motor_on(struct iwm_softc* softc, int drive) {
	int result;

	if(drive < 0 || drive > 1) return -1;

	mutex_lock(&softc->lock);
	iwm_select_drive_locked(softc, drive);
	result = iwm_motor_on_locked(softc, drive);
	mutex_unlock(&softc->lock);

	return result;
}

void iwm_motor_off(struct iwm_softc* softc, int drive) {
	if(drive < 0 || drive > 1) return;

	mutex_lock(&softc->lock);
	iwm_select_drive_locked(softc, drive);
	iwm_motor_off_locked(softc, drive);
	mutex_unlock(&softc->lock);
}

int iwm_seek(struct iwm_softc* softc, int drive, int track) {
	int result;

	if(drive < 0 || drive > 1) return -1;

	mutex_lock(&softc->lock);
	iwm_select_drive_locked(softc, drive);
	result = iwm_seek_locked(softc, drive, track);
	mutex_unlock(&softc->lock);

	return result;
}

int iwm_read_track(struct iwm_softc* softc, int drive, int track, int side, unsigned char* data, unsigned int len) {
	unsigned int i;

	if(drive < 0 || drive > 1) return -1;

	mutex_lock(&softc->lock);
	iwm_select_drive_locked(softc, drive);

	if(iwm_motor_on_locked(softc, drive) != 0) {
		mutex_unlock(&softc->lock);
		return -1;
	}

	if(iwm_seek_locked(softc, drive, track) != 0) {
		mutex_unlock(&softc->lock);
		return -1;
	}

	iwm_set_side(softc, side);
	iwm_set_q(softc, 0, 0);

	for(i = 0; i < len; i++) {
		data[i] = iwm_read_reg(softc, IWM_Q6L);
		iwm_delay();
	}

	mutex_unlock(&softc->lock);

	return 0;
}

static int iwm_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int iwm_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct iwm_softc* softc;
	int		  i;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	bus_space_init(&softc->space, args->locators);
	softc->space.port = DEVICE_LOCATOR_UNSET;

	MAC_VIA(VIA_DDRA) |= 0x20;

	mutex_init(&softc->lock);

	softc->drive = -1;
	softc->side  = -1;

	for(i = 0; i < 2; i++) softc->drives[i].track = -1;

	iwm_set_q(softc, 0, 0);
	iwm_write_reg(softc, IWM_MTR_ON, 0);
	iwm_select_drive_locked(softc, 0);

	return 0;
}

static void iwm_detach(struct device* self) {
	struct iwm_softc* softc = self->softc;
	int		  i;

	if(softc == NULL) return;

	mutex_lock(&softc->lock);

	for(i = 0; i < 2; i++) {
		iwm_select_drive_locked(softc, i);
		iwm_motor_off_locked(softc, i);
	}

	iwm_write_reg(softc, IWM_MTR_OFF, 0);

	mutex_unlock(&softc->lock);

	free(softc);
	self->softc = NULL;
}

struct device_driver iwm_driver = {
    "iwm",
    iwm_match,
    iwm_attach,
    NULL,
    iwm_detach,
    NULL};
