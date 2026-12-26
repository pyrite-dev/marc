#include <sys/device.h>
#include <sys/bus.h>
#include <sys/spinlock.h>

#include "ncr.h"
#include "scsi.h"

#include <stdlib.h>
#include <string.h>

/* note to self: 5380 only transmits data when data bus is asserted... */

struct ncr_softc {
	struct scsi_transport transport;

	bus_space_t space;
	spinlock_t  lock;

	/* Mac II pseudo-DMA windows, NULL when the machine has none */
	volatile unsigned int* dma_read;
	volatile unsigned int* dma_write;
};

#define NCR_SELECT_TIMEOUT 1000
#define NCR_PHASE_GUARD	   100000
#define NCR_REQ_GUARD	   100000
#define NCR_ARB_GUARD	   1000

static void ncr_reset(struct ncr_softc* softc) {
	bus_space_write8(&softc->space, NCR_ICR, NCR_ICR_RST);
	bus_space_write8(&softc->space, NCR_ICR, 0);
}

static void ncr_ack(struct ncr_softc* softc) {
	bus_space_write8(&softc->space, NCR_ICR, NCR_ICR_ACK);
	bus_space_write8(&softc->space, NCR_ICR, 0);
}

static void ncr_ack_data(struct ncr_softc* softc) {
	bus_space_write8(&softc->space, NCR_ICR, NCR_ICR_DATA | NCR_ICR_ACK);
	bus_space_write8(&softc->space, NCR_ICR, NCR_ICR_DATA);
}

static int ncr_wait_req(struct ncr_softc* softc) {
	int i;

	for(i = 0; i < NCR_REQ_GUARD; i++) {
		if(bus_space_read8(&softc->space, NCR_CSR) & NCR_CSR_REQ) return 1;
	}

	return 0;
}

static int ncr_dma_transfer(struct ncr_softc* softc, unsigned char* data, unsigned int len, int read) {
	unsigned int* p = (unsigned int*)data;
	unsigned int  i;
	int	      guard;

	if(len < 512 || (len & 3) != 0 || ((paddr_t)data & 3) != 0) return -1;

	bus_space_write8(&softc->space, NCR_MODE, NCR_MODE_DMA);

	if(read) {
		/* Start DMA initiator receive, then let the first BSR read
		   start the transfer. */
		bus_space_write8(&softc->space, NCR_RESET, 0);

		for(i = 0; i < len / 4; i++) {
			for(guard = 0; guard < NCR_REQ_GUARD; guard++) {
				if(bus_space_read8(&softc->space, NCR_BSR) & NCR_BSR_DRQ) break;
			}
			if(guard == NCR_REQ_GUARD) goto fail;

			p[i] = *softc->dma_read;
		}
	} else {
		/* Start DMA send. */
		bus_space_write8(&softc->space, NCR_BSR, 0);

		for(i = 0; i < len / 4; i++) {
			for(guard = 0; guard < NCR_REQ_GUARD; guard++) {
				if(bus_space_read8(&softc->space, NCR_BSR) & NCR_BSR_DRQ) break;
			}
			if(guard == NCR_REQ_GUARD) goto fail;

			*softc->dma_write = p[i];
		}
	}

	bus_space_write8(&softc->space, NCR_MODE, 0);

	return 0;

fail:
	bus_space_write8(&softc->space, NCR_MODE, 0);
	return -1;
}

static int ncr_probe(struct ncr_softc* softc) {
	static const unsigned char tcr_patterns[]  = {0x05, 0x0a};
	static const unsigned char mode_patterns[] = {0x24, 0x18};
	unsigned int		   i;
	int			   ok = 1;

	for(i = 0; i < sizeof(tcr_patterns) && ok; i++) {
		bus_space_write8(&softc->space, NCR_TCR, tcr_patterns[i]);
		if(bus_space_read8(&softc->space, NCR_TCR) != tcr_patterns[i]) ok = 0;
	}

	for(i = 0; i < sizeof(mode_patterns) && ok; i++) {
		bus_space_write8(&softc->space, NCR_MODE, mode_patterns[i]);
		if(bus_space_read8(&softc->space, NCR_MODE) != mode_patterns[i]) ok = 0;
	}

	bus_space_write8(&softc->space, NCR_TCR, 0);
	bus_space_write8(&softc->space, NCR_MODE, 0);

	return ok;
}

static int ncr_exec_command(struct device* hba, unsigned int target, unsigned int lun, const unsigned char* cdb, unsigned int cdb_len, unsigned char* data, unsigned int data_len, int data_read) {
	struct ncr_softc* softc = hba->softc;
	unsigned int	  i;
	int		  guard;
	int		  in_done;
	int		  out_done;
	int		  use_dma;
	unsigned char	  csr;
	unsigned char	  status;
	unsigned char	  msg;

	use_dma = softc->dma_read != NULL && softc->dma_write != NULL &&
		  data_len >= 512 && (data_len & 3) == 0 && ((paddr_t)data & 3) == 0;

	spinlock_lock(&softc->lock);

	bus_space_write8(&softc->space, NCR_TCR, 0);
	bus_space_write8(&softc->space, NCR_ICR, 0);
	bus_space_write8(&softc->space, NCR_MODE, 0);

	bus_space_write8(&softc->space, NCR_DATA, 1 << 7);
	bus_space_write8(&softc->space, NCR_MODE, NCR_MODE_ARB);

	for(i = 0; i < NCR_ARB_GUARD; i++) {
		if(bus_space_read8(&softc->space, NCR_ICR) & NCR_ICR_AIP) break;
	}
	if(i == NCR_ARB_GUARD) goto error;

	bus_space_write8(&softc->space, NCR_ICR, NCR_ICR_BSY | NCR_ICR_SEL);
	bus_space_write8(&softc->space, NCR_MODE, 0);
	bus_space_write8(&softc->space, NCR_DATA, (1 << 7) | (1 << target));
	bus_space_write8(&softc->space, NCR_ICR, NCR_ICR_BSY | NCR_ICR_SEL | NCR_ICR_DATA);
	bus_space_write8(&softc->space, NCR_ICR, NCR_ICR_SEL | NCR_ICR_DATA);

	for(i = 0; i < NCR_SELECT_TIMEOUT; i++) {
		if(bus_space_read8(&softc->space, NCR_CSR) & NCR_CSR_BSY) break;
	}
	if(i == NCR_SELECT_TIMEOUT) {
		bus_space_write8(&softc->space, NCR_ICR, 0);
		spinlock_unlock(&softc->lock);
		return -1;
	}

	bus_space_write8(&softc->space, NCR_ICR, 0);

	bus_space_write8(&softc->space, NCR_TCR, NCR_TCR_CD);

	for(i = 0; i < cdb_len; i++) {
		if(!ncr_wait_req(softc)) goto error;
		bus_space_write8(&softc->space, NCR_DATA, cdb[i]);
		ncr_ack_data(softc);
	}

	in_done	 = 0;
	out_done = 0;

	for(guard = 0; guard < NCR_PHASE_GUARD; guard++) {
		csr = bus_space_read8(&softc->space, NCR_CSR);

		if(NCR_PHASE(csr) == NCR_PHASE_STATUS) break;

		if(NCR_PHASE(csr) == NCR_PHASE_DATA_IN) {
			if(!data_read || in_done) goto error;
			in_done = 1;

			bus_space_write8(&softc->space, NCR_ICR, 0);
			bus_space_write8(&softc->space, NCR_TCR, NCR_TCR_PHASE(csr));

			if(use_dma) {
				if(ncr_dma_transfer(softc, data, data_len, 1) != 0) goto error;
			} else {
				for(i = 0; i < data_len; i++) {
					if(!ncr_wait_req(softc)) goto error;
					data[i] = bus_space_read8(&softc->space, NCR_DATA);
					ncr_ack(softc);
				}
			}
		} else if(NCR_PHASE(csr) == NCR_PHASE_DATA_OUT) {
			if(data_read || out_done) goto error;
			out_done = 1;

			bus_space_write8(&softc->space, NCR_TCR, NCR_TCR_PHASE(csr));

			if(use_dma) {
				if(ncr_dma_transfer(softc, data, data_len, 0) != 0) goto error;
			} else {
				for(i = 0; i < data_len; i++) {
					if(!ncr_wait_req(softc)) goto error;
					bus_space_write8(&softc->space, NCR_DATA, data[i]);
					ncr_ack_data(softc);
				}
			}
		}
	}
	if(guard == NCR_PHASE_GUARD) goto error;

	bus_space_write8(&softc->space, NCR_ICR, 0);

	if(!ncr_wait_req(softc)) goto error;
	status = bus_space_read8(&softc->space, NCR_DATA);
	ncr_ack(softc);

	csr = bus_space_read8(&softc->space, NCR_CSR);
	if(NCR_PHASE(csr) != NCR_PHASE_MESSAGE_IN) goto error;

	if(!ncr_wait_req(softc)) goto error;
	msg = bus_space_read8(&softc->space, NCR_DATA);
	if(msg != 0) goto error;

	ncr_ack(softc);

	if(bus_space_read8(&softc->space, NCR_CSR) & NCR_CSR_BSY) goto error;

	spinlock_unlock(&softc->lock);

	return status;

error:
	ncr_reset(softc);
	spinlock_unlock(&softc->lock);
	return -1;
}

static int ncr_exec(struct device* hba, unsigned int target, unsigned int lun, const unsigned char* cdb, unsigned int cdb_len, unsigned char* data, unsigned int data_len, int data_read) {
	unsigned char sense[18];
	unsigned char rcdb[6];
	int	      status;

	status = ncr_exec_command(hba, target, lun, cdb, cdb_len, data, data_len, data_read);
	if(status != SCSI_STATUS_CHECK_CONDITION) return status;

	rcdb[0] = SCSI_OP_REQUEST_SENSE;
	rcdb[1] = (lun & 7) << 5;
	rcdb[2] = 0;
	rcdb[3] = 0;
	rcdb[4] = sizeof(sense);
	rcdb[5] = 0;

	if(ncr_exec_command(hba, target, lun, rcdb, sizeof(rcdb), sense, sizeof(sense), 1) != SCSI_STATUS_GOOD) return status;

	if((sense[2] & 0x0f) != 0x06) return status;
	return ncr_exec_command(hba, target, lun, cdb, cdb_len, data, data_len, data_read);
}

static int ncr_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int ncr_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct ncr_softc* softc;
	paddr_t		  locators[DEVICE_LOCATOR_COUNT];
	int		  i;

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = args->locators[i];
	if(locators[DEVICE_LOCATOR_ADDR] == 0x50f10000 &&
	   locators[DEVICE_LOCATOR_WADDR] == 0x50f12000)
		locators[DEVICE_LOCATOR_WADDR] = locators[DEVICE_LOCATOR_ADDR];
	bus_space_init(&softc->space, locators);

	if(softc->space.addr == 0x50f10000) {
		softc->dma_read	 = (volatile unsigned int*)(softc->space.addr - 0xa000);
		softc->dma_write = (volatile unsigned int*)(softc->space.addr + 0x2000);
	}

	if(!ncr_probe(softc)) {
		free(softc);
		return -1;
	}

	spinlock_init(&softc->lock);

	softc->transport.exec = ncr_exec;

	ncr_reset(softc);

	return 0;
}

static void ncr_detach(struct device* self) {
	struct ncr_softc* softc = self->softc;

	free(softc);
}

static void ncr_scan(struct device* self) {
	paddr_t locators[DEVICE_LOCATOR_COUNT];
	int	i;

	for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = DEVICE_LOCATOR_UNSET;

	device_attach_any(self, "scsibus", locators);
}

struct device_driver ncr_driver = {
    "ncr",
    ncr_match,
    ncr_attach,
    NULL,
    ncr_detach,
    ncr_scan};
