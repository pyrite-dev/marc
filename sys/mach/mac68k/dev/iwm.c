#include <sys/device.h>
#include <sys/bus.h>

#include <machine/mac_hw.h>
#include <machine/mac_machine.h>

#include "iwm.h"
#include "../../../dev/via.h"

#define IWM_VIA(n) (*(volatile unsigned char*)(mac68k_machine.via_addr + 512 * (n)))

#include <stdlib.h>
#include <string.h>

static void iwm_delay(void) {
	volatile int i;

	for(i = 0; i < 16; i++);
}

static unsigned char iwm_read_reg(struct iwm_softc* softc, int reg) {
	return bus_space_read8(&softc->space, reg);
}

static void iwm_write_reg(struct iwm_softc* softc, int reg, unsigned char value) {
	bus_space_write8(&softc->space, reg, value);
	iwm_delay();
}

static void iwm_set_side(struct iwm_softc* softc, int side) {
	unsigned char ora;

	if(softc->side == side) return;

	ora = IWM_VIA(VIA_ORA);
	if(side)
		ora |= 0x20;
	else
		ora &= ~0x20;
	IWM_VIA(VIA_ORA) = ora;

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
	int	      ca0 = (reg >> 1) & 1;
	int	      ca1 = (reg >> 2) & 1;
	int	      ca2 = (reg >> 3) & 1;
	unsigned char value;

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

static void iwm_leave_ism(struct iwm_softc* softc);

static int iwm_wait_ready(struct iwm_softc* softc) {
	unsigned int i;

	for(i = 0; i < 2000000; i++) {
		if(!iwm_read_status(softc, IWM_DR_READY)) return 0;
	}

	return -1;
}

static int iwm_motor_on_locked(struct iwm_softc* softc, int drive) {
	if(softc->drives[drive].motor) return 0;

	iwm_write_reg(softc, IWM_MTR_ON, 0);
	iwm_write_drive_reg(softc, IWM_WR_MOTORON);
	softc->drives[drive].motor = 1;

	return iwm_wait_ready(softc);
}

static void iwm_motor_off_locked(struct iwm_softc* softc, int drive) {
	if(softc->ism) iwm_leave_ism(softc);
	if(!softc->drives[drive].motor) return;

	iwm_write_drive_reg(softc, IWM_WR_MOTOROFF);
	iwm_write_reg(softc, IWM_MTR_OFF, 0);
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

static int iwm_disk_present_locked(struct iwm_softc* softc) {
	return !iwm_read_status(softc, IWM_DR_CISTN);
}

/*
 * SWIM ISM mode for IBM PC (MFM) floppy disks
 */
static unsigned char iwm_ism_read(struct iwm_softc* softc, int reg) {
	return bus_space_read8(&softc->space, reg);
}

static void iwm_ism_write(struct iwm_softc* softc, int reg, unsigned char value) {
	bus_space_write8(&softc->space, reg, value);
	iwm_delay();
}

/* The IWM latches are cleared whenever the chip changes mode. */
static void iwm_forget_iwm(struct iwm_softc* softc) {
	softc->drive = -1;
	softc->side  = -1;

	softc->drives[0].motor = 0;
	softc->drives[1].motor = 0;
}

static void iwm_enter_ism(struct iwm_softc* softc) {
	/* the switch requires Q6 and Q7 set and the motor latch off */
	iwm_write_reg(softc, IWM_MTR_OFF, 0);
	iwm_set_q(softc, 1, 1);

	/* the SWIM 0x57,0x17,0x57,0x57 sequence selects ISM mode */
	iwm_write_reg(softc, IWM_Q7H, 0x57);
	iwm_write_reg(softc, IWM_Q7H, 0x17);
	iwm_write_reg(softc, IWM_Q7H, 0x57);
	iwm_write_reg(softc, IWM_Q7H, 0x57);

	softc->ism = 1;
	iwm_forget_iwm(softc);
}

static void iwm_leave_ism(struct iwm_softc* softc) {
	if(!softc->ism) return;

	/* clearing the always-one bit returns the SWIM to IWM mode */
	iwm_ism_write(softc, SWIM_MODE, SWIM_MODE_ALWAYS1);

	softc->ism = 0;
	iwm_forget_iwm(softc);
}

static void iwm_force_iwm(struct iwm_softc* softc) {
	/* don't let this access be taken as a mode-register write */
	if(!softc->ism) iwm_set_q(softc, 0, 0);

	/* this works whether the chip is currently in IWM or ISM mode */
	iwm_write_reg(softc, IWM_PH3L, SWIM_MODE_ALWAYS1);

	softc->ism = 0;
	iwm_forget_iwm(softc);
}

static unsigned short iwm_crc16(const unsigned char* p, unsigned int len) {
	unsigned short crc = 0xffff;
	unsigned int   i;

	while(len--) {
		crc ^= (unsigned short)(*p++) << 8;

		for(i = 0; i < 8; i++) crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
	}

	return crc;
}

static int iwm_mfm_mark(struct iwm_softc* softc, unsigned int i) {
	return (softc->mfm_marks[i >> 3] >> (i & 7)) & 1;
}

static int iwm_mfm_read_track_locked(struct iwm_softc* softc, int drive, int track, int side) {
	unsigned int i;

	if(softc->mfm_cache_valid && softc->mfm_cache_drive == drive && softc->mfm_cache_track == track && softc->mfm_cache_side == side) return 0;

	iwm_leave_ism(softc);
	iwm_select_drive_locked(softc, drive);

	if(iwm_motor_on_locked(softc, drive) != 0) return -1;
	if(iwm_seek_locked(softc, drive, track) != 0) return -1;
	iwm_set_side(softc, side);

	iwm_enter_ism(softc);

	iwm_ism_write(softc, SWIM_SETUP, SWIM_SETUP_IBM_DATA);
	iwm_ism_write(softc, SWIM_HANDSHK, SWIM_MODE_MOTORON | (drive ? SWIM_MODE_ENBL2 : SWIM_MODE_ENBL1) | (side ? SWIM_MODE_SIDE : 0));

	/* start a read and let the ISM decode the whole track */
	iwm_ism_write(softc, SWIM_MODE, SWIM_MODE_ACTION);
	iwm_ism_write(softc, SWIM_HANDSHK, SWIM_MODE_CLR_FIFO | SWIM_MODE_ACTION);

	memset(softc->mfm_marks, 0, sizeof(softc->mfm_marks));

	for(i = 0; i < sizeof(softc->mfm_cache); i++) {
		unsigned char hs = iwm_ism_read(softc, SWIM_HANDSHK);

		if(!(hs & 0x80)) break;
		softc->mfm_cache[i] = iwm_ism_read(softc, SWIM_DATA);
		if(hs & 0x01) softc->mfm_marks[i >> 3] |= 1 << (i & 7);
	}

	iwm_ism_write(softc, SWIM_MODE, SWIM_MODE_ACTION);
	iwm_leave_ism(softc);

	softc->mfm_cache_len   = i;
	softc->mfm_cache_drive = drive;
	softc->mfm_cache_track = track;
	softc->mfm_cache_side  = side;
	softc->mfm_cache_valid = 1;

	return i == 0 ? -1 : 0;
}

static int iwm_mfm_find_sector(struct iwm_softc* softc, int track, int side, int sector, void* data) {
	unsigned int i;

	for(i = 0; i + 10 <= softc->mfm_cache_len; i++) {
		unsigned int j;

		if(!iwm_mfm_mark(softc, i) || softc->mfm_cache[i] != 0xa1) continue;
		if(!iwm_mfm_mark(softc, i + 1) || softc->mfm_cache[i + 1] != 0xa1) continue;
		if(!iwm_mfm_mark(softc, i + 2) || softc->mfm_cache[i + 2] != 0xa1) continue;
		if(softc->mfm_cache[i + 3] != 0xfe) continue;
		if(iwm_crc16(&softc->mfm_cache[i], 8) != ((softc->mfm_cache[i + 8] << 8) | softc->mfm_cache[i + 9])) continue;
		if(softc->mfm_cache[i + 4] != track || softc->mfm_cache[i + 5] != side) continue;
		if(softc->mfm_cache[i + 6] != sector || softc->mfm_cache[i + 7] != 2) continue;

		for(j = i + 10; j + 4 + IWM_SECTOR_SIZE + 2 <= softc->mfm_cache_len && j < i + 96; j++) {
			if(!iwm_mfm_mark(softc, j) || softc->mfm_cache[j] != 0xa1) continue;
			if(!iwm_mfm_mark(softc, j + 1) || softc->mfm_cache[j + 1] != 0xa1) continue;
			if(!iwm_mfm_mark(softc, j + 2) || softc->mfm_cache[j + 2] != 0xa1) continue;
			if(softc->mfm_cache[j + 3] != 0xfb) continue;
			if(iwm_crc16(&softc->mfm_cache[j], 4 + IWM_SECTOR_SIZE) != ((softc->mfm_cache[j + 4 + IWM_SECTOR_SIZE] << 8) | softc->mfm_cache[j + 5 + IWM_SECTOR_SIZE])) continue;

			memcpy(data, &softc->mfm_cache[j + 4], IWM_SECTOR_SIZE);

			return 0;
		}
	}

	return -1;
}

/*
 * Macintosh GCR (6-and-2) sector encoding.
 */
#define IWM_SECTOR_TAG 12
#define IWM_SECTOR_RAW (IWM_SECTOR_TAG + IWM_SECTOR_SIZE)
#define IWM_GCR_BYTES  703

static const unsigned char iwm_gcr_encode[64] = {
    0x96, 0x97, 0x9a, 0x9b, 0x9d, 0x9e, 0x9f, 0xa6,
    0xa7, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb2, 0xb3,
    0xb4, 0xb5, 0xb6, 0xb7, 0xb9, 0xba, 0xbb, 0xbc,
    0xbd, 0xbe, 0xbf, 0xcb, 0xcd, 0xce, 0xcf, 0xd3,
    0xd6, 0xd7, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde,
    0xdf, 0xe5, 0xe6, 0xe7, 0xe9, 0xea, 0xeb, 0xec,
    0xed, 0xee, 0xef, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6,
    0xf7, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff};

static unsigned char iwm_gcr_decode_table[256];
static int	     iwm_gcr_ready;

static int iwm_gcr_decode(unsigned char value) {
	int decoded = iwm_gcr_decode_table[value];

	return decoded < 64 ? decoded : -1;
}

static int iwm_gcr_decode_sector(const unsigned char* enc, unsigned char* out) {
	unsigned int c1 = 0, c2 = 0, c3 = 0;
	int	     in = 0;
	int	     o	= 0;
	int	     j;

	for(j = 0; j <= 174; j++) {
		int	      w4 = iwm_gcr_decode(enc[o++]);
		int	      w1 = iwm_gcr_decode(enc[o++]);
		int	      w2 = iwm_gcr_decode(enc[o++]);
		int	      w3 = 0;
		unsigned char b1, b2, b3;
		unsigned char v1, v2;

		if(w4 < 0 || w1 < 0 || w2 < 0) return -1;

		if(j != 174) {
			w3 = iwm_gcr_decode(enc[o++]);
			if(w3 < 0) return -1;
		}

		b1 = (unsigned char)(((w4 & 0x30) << 2) | w1);
		b2 = (unsigned char)(((w4 & 0x0c) << 4) | w2);
		b3 = (unsigned char)(((w4 & 0x03) << 6) | w3);

		c1 = (c1 & 0xff) << 1;
		if(c1 & 0x100) c1++;
		v1	  = b1 ^ (unsigned char)c1;
		out[in++] = v1;
		c3 += v1;
		if(c1 & 0x100) {
			c3++;
			c1 &= 0xff;
		}

		v2	  = b2 ^ (unsigned char)c3;
		out[in++] = v2;
		c2 += v2;
		if(c3 > 0xffu) {
			c2++;
			c3 &= 0xff;
		}

		if(j == 174) break;

		{
			unsigned char v3 = b3 ^ (unsigned char)c2;

			out[in++] = v3;
			c1 += v3;
			if(c2 > 0xffu) {
				c1++;
				c2 &= 0xff;
			}
		}
	}

	if(in != IWM_SECTOR_RAW) return -1;

	{
		int c4	= iwm_gcr_decode(enc[o++]);
		int cc3 = iwm_gcr_decode(enc[o++]);
		int cc2 = iwm_gcr_decode(enc[o++]);
		int cc1 = iwm_gcr_decode(enc[o++]);

		if(c4 < 0 || cc3 < 0 || cc2 < 0 || cc1 < 0) return -1;
		if(c4 != (int)(((c1 & 0xc0) >> 6) | ((c2 & 0xc0) >> 4) | ((c3 & 0xc0) >> 2))) return -1;
		if((int)(c3 & 0x3f) != cc3 || (int)(c2 & 0x3f) != cc2 || (int)(c1 & 0x3f) != cc1) return -1;
	}

	return 0;
}

static int iwm_gcr_find_sector(struct iwm_softc* softc, int track, int side, int sector, void* data) {
	unsigned char decoded[IWM_SECTOR_RAW];
	unsigned int  i;

	for(i = 0; i + 8 < softc->cache_len; i++) {
		int t, s, hthigh, format, checksum;

		if(softc->cache[i] != 0xd5 || softc->cache[i + 1] != 0xaa || softc->cache[i + 2] != 0x96) continue;

		t	 = iwm_gcr_decode(softc->cache[i + 3]);
		s	 = iwm_gcr_decode(softc->cache[i + 4]);
		hthigh	 = iwm_gcr_decode(softc->cache[i + 5]);
		format	 = iwm_gcr_decode(softc->cache[i + 6]);
		checksum = iwm_gcr_decode(softc->cache[i + 7]);

		if(t < 0 || s < 0 || hthigh < 0 || format < 0 || checksum < 0) continue;
		if(((t ^ s ^ hthigh ^ format) & 0x3f) != checksum) continue;

		t |= (hthigh & 1) << 6;

		if(t != track || s != sector || ((hthigh >> 5) & 1) != side) continue;

		{
			unsigned int j;

			for(j = i + 8; j + 4 < softc->cache_len && j < i + 96; j++) {
				int stored;

				if(softc->cache[j] != 0xd5 || softc->cache[j + 1] != 0xaa || softc->cache[j + 2] != 0xad) continue;

				stored = iwm_gcr_decode(softc->cache[j + 3]);
				if(stored < 0 || stored != sector) continue;

				if(j + 4 + IWM_GCR_BYTES + 4 > softc->cache_len) break;
				if(iwm_gcr_decode_sector(&softc->cache[j + 4], decoded) != 0) continue;

				memcpy(data, decoded + IWM_SECTOR_TAG, IWM_SECTOR_SIZE);

				return 0;
			}
		}

		i += 7;
	}

	return -1;
}

static int iwm_gcr_detect_format(struct iwm_softc* softc) {
	unsigned int i;

	for(i = 0; i + 8 < softc->cache_len; i++) {
		int t, s, hthigh, format, checksum;

		if(softc->cache[i] != 0xd5 || softc->cache[i + 1] != 0xaa || softc->cache[i + 2] != 0x96) continue;

		t	 = iwm_gcr_decode(softc->cache[i + 3]);
		s	 = iwm_gcr_decode(softc->cache[i + 4]);
		hthigh	 = iwm_gcr_decode(softc->cache[i + 5]);
		format	 = iwm_gcr_decode(softc->cache[i + 6]);
		checksum = iwm_gcr_decode(softc->cache[i + 7]);

		if(t < 0 || s < 0 || hthigh < 0 || format < 0 || checksum < 0) continue;
		if(s >= 12) continue;
		if(((t ^ s ^ hthigh ^ format) & 0x3f) != checksum) continue;

		return format;
	}

	return -1;
}

static int iwm_mfm_map_sector(unsigned int block, int spt, int* track, int* side, int* sector) {
	unsigned int per_track = spt * 2;

	if(spt <= 0) return -1;

	*track = block / per_track;
	if(*track >= IWM_TRACKS) return -1;

	*side	= (block % per_track) / spt;
	*sector = (block % spt) + 1;

	return 0;
}

static int iwm_gcr_map_sector(struct iwm_softc* softc, int drive, unsigned int block, int* track, int* side, int* sector) {
	static const unsigned char sectors_per_track[5] = {12, 11, 10, 9, 8};
	unsigned int		   base			= 0;
	int			   sides		= softc->drives[drive].sides;
	int			   t;

	for(t = 0; t < IWM_TRACKS; t++) {
		unsigned int count = sectors_per_track[t / 16] * sides;

		if(block < base + count) {
			unsigned int off = block - base;

			*track	= t;
			*side	= off / sectors_per_track[t / 16];
			*sector = off % sectors_per_track[t / 16];

			return 0;
		}

		base += count;
	}

	return -1;
}

static int iwm_cache_track_locked(struct iwm_softc* softc, int drive, int track, int side) {
	unsigned int i;

	if(softc->cache_valid && softc->cache_drive == drive && softc->cache_track == track && softc->cache_side == side) return 0;

	if(iwm_seek_locked(softc, drive, track) != 0) return -1;

	iwm_set_side(softc, side);
	iwm_set_q(softc, 0, 0);

	for(i = 0; i < sizeof(softc->cache); i++) {
		unsigned char value;
		unsigned int  guard = 0;

		do {
			value = iwm_read_reg(softc, IWM_Q6L);
			if(++guard > 100000) return -1;
		} while(!(value & 0x80));

		softc->cache[i] = value;
	}

	softc->cache_drive = drive;
	softc->cache_track = track;
	softc->cache_side  = side;
	softc->cache_len   = sizeof(softc->cache);
	softc->cache_valid = 1;

	return 0;
}

static int iwm_fd_probe(struct device* controller, unsigned int drive, struct fd_geometry* geometry) {
	struct iwm_softc* softc = controller->softc;
	unsigned char	  probe[IWM_SECTOR_SIZE];
	int		  format;
	int		  sides;
	int		  result = -1;

	if(drive > 1) return -1;

	mutex_lock(&softc->lock);
	iwm_force_iwm(softc);
	iwm_select_drive_locked(softc, drive);

	if(!iwm_disk_present_locked(softc)) goto out;
	if(iwm_motor_on_locked(softc, drive) != 0) goto out;

	softc->drives[drive].mfm = 0;
	softc->drives[drive].spt = 0;

	/* HD (1.44 MB) media is MFM and has to go through ISM mode */
	if(iwm_read_status(softc, IWM_DR_TWOMEG) == 0) {
		softc->drives[drive].mfm   = 1;
		softc->drives[drive].spt   = IWM_MFM_SECTORS;
		softc->drives[drive].sides = 2;

		if(iwm_mfm_read_track_locked(softc, drive, 0, 0) != 0) goto out;
		if(iwm_mfm_find_sector(softc, 0, 0, 1, probe) != 0) goto out;

		geometry->sectors = IWM_TRACKS * 2 * IWM_MFM_SECTORS;
		result		  = 0;

		goto out;
	}

	softc->cache_valid	   = 0;
	softc->drives[drive].sides = 0;

	if(iwm_cache_track_locked(softc, drive, 0, 0) == 0) {
		format = iwm_gcr_detect_format(softc);

		if(format >= 0) {
			sides = (format & 0x20) ? 2 : 1;

			if(iwm_gcr_find_sector(softc, 0, 0, 0, probe) == 0) {
				softc->drives[drive].sides = sides;
				geometry->sectors	   = sides == 1 ? 800 : 1600;
				result			   = 0;

				goto out;
			}
		}
	}

	/* DD media without GCR headers is 720K MFM (9 sectors per track) */
	softc->drives[drive].mfm   = 1;
	softc->drives[drive].spt   = IWM_MFM_DD_SECTORS;
	softc->drives[drive].sides = 2;

	if(iwm_mfm_read_track_locked(softc, drive, 0, 0) != 0) goto out;
	if(iwm_mfm_find_sector(softc, 0, 0, 1, probe) != 0) goto out;

	geometry->sectors = IWM_TRACKS * 2 * IWM_MFM_DD_SECTORS;
	result		  = 0;

out:
	if(result != 0) iwm_motor_off_locked(softc, drive);

	mutex_unlock(&softc->lock);

	return result;
}

static int iwm_fd_read(struct device* controller, unsigned int drive, unsigned int sector, void* data) {
	struct iwm_softc* softc = controller->softc;
	int		  track;
	int		  side;
	int		  track_sector;
	int		  result = -1;

	if(drive > 1 || softc->drives[drive].sides == 0) return -1;

	if(softc->drives[drive].mfm) {
		if(iwm_mfm_map_sector(sector, softc->drives[drive].spt, &track, &side, &track_sector) != 0) return -1;
	} else {
		if(iwm_gcr_map_sector(softc, drive, sector, &track, &side, &track_sector) != 0) return -1;
	}

	mutex_lock(&softc->lock);

	if(softc->drives[drive].mfm) {
		if(iwm_mfm_read_track_locked(softc, drive, track, side) != 0) goto out;
		if(iwm_mfm_find_sector(softc, track, side, track_sector, data) != 0) goto out;
	} else {
		iwm_select_drive_locked(softc, drive);

		if(iwm_motor_on_locked(softc, drive) != 0) goto out;
		if(iwm_cache_track_locked(softc, drive, track, side) != 0) goto out;
		if(iwm_gcr_find_sector(softc, track, side, track_sector, data) != 0) goto out;
	}

	result = 0;

out:
	mutex_unlock(&softc->lock);

	return result;
}

static void iwm_fd_motor(struct device* controller, unsigned int drive, int on) {
	struct iwm_softc* softc = controller->softc;

	if(drive > 1) return;

	mutex_lock(&softc->lock);
	iwm_select_drive_locked(softc, drive);

	if(on)
		iwm_motor_on_locked(softc, drive);
	else
		iwm_motor_off_locked(softc, drive);

	mutex_unlock(&softc->lock);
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

	IWM_VIA(VIA_DDRA) |= 0x20;

	mutex_init(&softc->lock);

	softc->drive = -1;
	softc->side  = -1;

	for(i = 0; i < 2; i++) softc->drives[i].track = -1;

	softc->transport.probe = iwm_fd_probe;
	softc->transport.read  = iwm_fd_read;
	softc->transport.write = NULL;
	softc->transport.motor = iwm_fd_motor;

	if(!iwm_gcr_ready) {
		memset(iwm_gcr_decode_table, 0xff, sizeof(iwm_gcr_decode_table));
		for(i = 0; i < 64; i++) iwm_gcr_decode_table[iwm_gcr_encode[i]] = (unsigned char)i;
		iwm_gcr_ready = 1;
	}

	iwm_force_iwm(softc);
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

	iwm_leave_ism(softc);

	for(i = 0; i < 2; i++) {
		iwm_select_drive_locked(softc, i);
		iwm_motor_off_locked(softc, i);
	}

	iwm_write_reg(softc, IWM_MTR_OFF, 0);

	mutex_unlock(&softc->lock);

	free(softc);
	self->softc = NULL;
}

static void iwm_scan(struct device* self) {
	paddr_t locators[DEVICE_LOCATOR_COUNT];
	int	i;
	int	drive;

	for(drive = 0; drive < 2; drive++) {
		for(i = 0; i < DEVICE_LOCATOR_COUNT; i++) locators[i] = DEVICE_LOCATOR_UNSET;
		locators[DEVICE_LOCATOR_DRIVE] = drive;

		device_attach_any(self, "fd", locators);
	}
}

struct device_driver iwm_driver = {
    "iwm",
    iwm_match,
    iwm_attach,
    NULL,
    iwm_detach,
    iwm_scan};
