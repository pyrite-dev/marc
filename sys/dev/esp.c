#include <sys/device.h>
#include <sys/bus.h>

#include "scsi.h"

#include <stdlib.h>
#include <string.h>

#define ESP_TCLOW   0x0
#define ESP_TCMID   0x1
#define ESP_FIFO    0x2
#define ESP_CMD     0x3
#define ESP_STATUS  0x4
#define ESP_INTR    0x5
#define ESP_FFLAGS  0x7
#define ESP_CFG1    0x8
#define ESP_CFG2    0xb
#define ESP_CFG3    0xc
#define ESP_SELID   0x4

#define ESP_STATUS_PHASE 0x07
#define ESP_STATUS_INT   0x80

#define ESP_INTR_DC 0x20
#define ESP_INTR_IL 0x40

#define ESP_PHASE_DATA_OUT 0
#define ESP_PHASE_DATA_IN  1
#define ESP_PHASE_STATUS   3
#define ESP_PHASE_MSG_IN   7

#define ESP_CMD_RESET   0x02
#define ESP_CMD_RSTBUS  0x03
#define ESP_CMD_TI      0x10
#define ESP_CMD_ICCS    0x11
#define ESP_CMD_MSGOK   0x12
#define ESP_CMD_SELATN  0x42
#define ESP_CMD_DMA     0x80

#define ESP_SELECT_TIMEOUT 1000000
#define ESP_XFER_TIMEOUT   1000000

struct esp_softc {
	struct scsi_transport transport;
	bus_space_t		  space;
	volatile unsigned short* pdma;
};

static unsigned char esp_read(struct esp_softc* softc, int reg) {
	return bus_space_read8(&softc->space, (paddr_t)reg);
}

static void esp_write(struct esp_softc* softc, int reg, unsigned char value) {
	bus_space_write8(&softc->space, (paddr_t)reg, value);
}

static int esp_wait_int(struct esp_softc* softc) {
	unsigned int i;

	for(i = 0; i < ESP_XFER_TIMEOUT; i++) {
		if(esp_read(softc, ESP_STATUS) & ESP_STATUS_INT) {
			(void)esp_read(softc, ESP_INTR);
			return 0;
		}
	}

	return -1;
}

static void esp_reset(struct esp_softc* softc) {
	esp_write(softc, ESP_CMD, ESP_CMD_RESET);
	esp_write(softc, ESP_CFG1, 0x07);
	esp_write(softc, ESP_CFG2, 0x08);
	esp_write(softc, ESP_CFG3, 0x00);
	esp_write(softc, ESP_CMD, ESP_CMD_RSTBUS);
	(void)esp_read(softc, ESP_INTR);
}

static int esp_select(struct esp_softc* softc, unsigned int target, const unsigned char* cdb, unsigned int cdb_len) {
	unsigned int i;
	unsigned char intr;

	esp_write(softc, ESP_SELID, target & 0x07);
	esp_write(softc, ESP_FIFO, 0x80);
	for(i = 0; i < cdb_len; i++) esp_write(softc, ESP_FIFO, cdb[i]);
	esp_write(softc, ESP_CMD, ESP_CMD_SELATN);

	for(i = 0; i < ESP_SELECT_TIMEOUT; i++) {
		if(esp_read(softc, ESP_STATUS) & ESP_STATUS_INT) break;
	}
	if(i == ESP_SELECT_TIMEOUT) return -1;

	intr = esp_read(softc, ESP_INTR);
	return (intr & (ESP_INTR_DC | ESP_INTR_IL)) ? -1 : 0;
}

static int esp_wait_data(struct esp_softc* softc) {
	unsigned int i;

	for(i = 0; i < ESP_XFER_TIMEOUT; i++) {
		if(esp_read(softc, ESP_STATUS) & ESP_STATUS_INT) {
			(void)esp_read(softc, ESP_INTR);
			return 0;
		}
	}

	return -1;
}

static int esp_transfer(struct esp_softc* softc, unsigned char* data, unsigned int len, int read) {
	unsigned int i;

	if(read) {
		for(i = 0; i + 1 < len; i += 2) {
			unsigned short value = *softc->pdma;

			data[i]     = (unsigned char)(value >> 8);
			data[i + 1] = (unsigned char)value;
		}
		if(i < len) data[i] = *(volatile unsigned char*)softc->pdma;
	} else {
		for(i = 0; i + 1 < len; i += 2) *softc->pdma = ((unsigned short)data[i] << 8) | data[i + 1];
		if(i < len) *(volatile unsigned char*)softc->pdma = data[i];
	}

	return esp_wait_data(softc);
}

static int esp_command(struct esp_softc* softc, unsigned int target, const unsigned char* cdb, unsigned int cdb_len, unsigned char* data, unsigned int data_len, int data_read) {
	unsigned char status;
	unsigned char phase;
	unsigned char intr;
	unsigned int  len;
	unsigned int  i;

	if(esp_select(softc, target, cdb, cdb_len) != 0) return -1;

	phase = esp_read(softc, ESP_STATUS) & ESP_STATUS_PHASE;
	if(data_len != 0 && (phase == ESP_PHASE_DATA_IN || phase == ESP_PHASE_DATA_OUT)) {
		len = data_len > 0xffff ? 0xffff : data_len;
		esp_write(softc, ESP_TCLOW, len & 0xff);
		esp_write(softc, ESP_TCMID, (len >> 8) & 0xff);
		esp_write(softc, ESP_CMD, ESP_CMD_TI | ESP_CMD_DMA);
		if(esp_transfer(softc, data, len, phase == ESP_PHASE_DATA_IN) != 0) {
			esp_write(softc, ESP_CMD, 0x01);
			return -1;
		}
	}

	if((esp_read(softc, ESP_STATUS) & ESP_STATUS_PHASE) != ESP_PHASE_STATUS) return 0xff;

	esp_write(softc, ESP_CMD, ESP_CMD_ICCS);
	if(esp_wait_int(softc) != 0) return 0xff;
	intr = esp_read(softc, ESP_INTR);
	if(intr & ESP_INTR_IL) return 0xff;

	len = esp_read(softc, ESP_FFLAGS) & 0x1f;
	if(len < 1) len = 1;
	if(len > 2) len = 2;
	status = 0xff;
	for(i = 0; i < len; i++) {
		unsigned char byte = esp_read(softc, ESP_FIFO);

		if(i == (len > 1 ? len - 2 : 0)) status = byte;
	}

	if((esp_read(softc, ESP_STATUS) & ESP_STATUS_PHASE) == ESP_PHASE_MSG_IN) {
		esp_write(softc, ESP_CMD, ESP_CMD_MSGOK);
		(void)esp_wait_int(softc);
	}

	(void)data_read;
	return status;
}

static int esp_exec(struct device* hba, unsigned int target, unsigned int lun, const unsigned char* cdb, unsigned int cdb_len, unsigned char* data, unsigned int data_len, int data_read) {
	struct esp_softc* softc = hba->softc;
	unsigned char	  sense[18];
	unsigned char	  rcdb[6];
	int		  status;

	(void)lun;
	status = esp_command(softc, target, cdb, cdb_len, data, data_len, data_read);
	if(status != SCSI_STATUS_CHECK_CONDITION) return status;

	rcdb[0] = SCSI_OP_REQUEST_SENSE;
	rcdb[1] = 0;
	rcdb[2] = 0;
	rcdb[3] = 0;
	rcdb[4] = sizeof(sense);
	rcdb[5] = 0;
	if(esp_command(softc, target, rcdb, sizeof(rcdb), sense, sizeof(sense), 1) != SCSI_STATUS_GOOD) return status;
	if((sense[2] & 0x0f) != 0x06) return status;

	return esp_command(softc, target, cdb, cdb_len, data, data_len, data_read);
}

static int esp_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int esp_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct esp_softc* softc;
	paddr_t		  pdma = args->locators[DEVICE_LOCATOR_WADDR];
	paddr_t		  locators[DEVICE_LOCATOR_COUNT];
	int		  i;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;
	memset(softc, 0, sizeof(*softc));

	for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = args->locators[i];
	locators[DEVICE_LOCATOR_WADDR] = locators[DEVICE_LOCATOR_ADDR];
	bus_space_init(&softc->space, locators);

	if(pdma == DEVICE_LOCATOR_UNSET || pdma == 0) {
		free(softc);
		self->softc = NULL;
		return -1;
	}
	softc->pdma = (volatile unsigned short*)pdma;
	esp_reset(softc);
	softc->transport.exec = esp_exec;
	return 0;
}

static void esp_detach(struct device* self) {
	free(self->softc);
	self->softc = NULL;
}

static void esp_scan(struct device* self) {
	paddr_t locators[DEVICE_LOCATOR_COUNT];
	int	i;

	for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = DEVICE_LOCATOR_UNSET;
	device_attach_any(self, "scsibus", locators);
}

struct device_driver esp_driver = {
    "esp",
    esp_match,
    esp_attach,
    NULL,
    esp_detach,
    esp_scan};
