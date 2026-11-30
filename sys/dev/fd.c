#include <sys/device.h>
#include <sys/disk.h>
#include <sys/diskdev.h>
#include <sys/major.h>

#include "iwm.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FD_TRACK_BYTES 12288
#define FD_SECTOR_SIZE 512
#define FD_SECTOR_TAG 12
#define FD_SECTOR_RAW (FD_SECTOR_TAG + FD_SECTOR_SIZE)
#define FD_GCR_BYTES 703

struct fd_softc {
	struct disk disk;

	struct iwm_softc* iwm;
	int		  drive;

	int	     sides;
	unsigned int nsectors;

	int	      raw_track;
	int	      raw_side;
	int	      raw_valid;
	unsigned int  raw_len;
	unsigned char raw[FD_TRACK_BYTES];
};

static const unsigned char fd_gcr_encode[64] = {
    0x96, 0x97, 0x9a, 0x9b, 0x9d, 0x9e, 0x9f, 0xa6,
    0xa7, 0xab, 0xac, 0xad, 0xae, 0xaf, 0xb2, 0xb3,
    0xb4, 0xb5, 0xb6, 0xb7, 0xb9, 0xba, 0xbb, 0xbc,
    0xbd, 0xbe, 0xbf, 0xcb, 0xcd, 0xce, 0xcf, 0xd3,
    0xd6, 0xd7, 0xd9, 0xda, 0xdb, 0xdc, 0xdd, 0xde,
    0xdf, 0xe5, 0xe6, 0xe7, 0xe9, 0xea, 0xeb, 0xec,
    0xed, 0xee, 0xef, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6,
    0xf7, 0xf9, 0xfa, 0xfb, 0xfc, 0xfd, 0xfe, 0xff};

static unsigned char fd_gcr_decode[256];
static int	     fd_gcr_ready;

static int fd_decode(unsigned char value) {
	int decoded = fd_gcr_decode[value];

	return decoded < 64 ? decoded : -1;
}

/*
 * Decode the 703-byte 6-and-2 data field into 12 tag bytes plus 512 data
 * bytes. Returns 0 when the encoded checksum matches.
 */
static int fd_decode_sector(const unsigned char* enc, unsigned char* out) {
	unsigned int c1 = 0, c2 = 0, c3 = 0;
	int	     in = 0;
	int	     o	= 0;
	int	     j;

	for(j = 0; j <= 174; j++) {
		int	      w4 = fd_decode(enc[o++]);
		int	      w1 = fd_decode(enc[o++]);
		int	      w2 = fd_decode(enc[o++]);
		int	      w3 = 0;
		unsigned char b1, b2, b3;
		unsigned char v1, v2;

		if(w4 < 0 || w1 < 0 || w2 < 0) return -1;

		if(j != 174) {
			w3 = fd_decode(enc[o++]);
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

	if(in != FD_SECTOR_RAW) return -1;

	{
		int c4	= fd_decode(enc[o++]);
		int cc3 = fd_decode(enc[o++]);
		int cc2 = fd_decode(enc[o++]);
		int cc1 = fd_decode(enc[o++]);

		if(c4 < 0 || cc3 < 0 || cc2 < 0 || cc1 < 0) return -1;
		if(c4 != (int)(((c1 & 0xc0) >> 6) | ((c2 & 0xc0) >> 4) | ((c3 & 0xc0) >> 2))) return -1;
		if((int)(c3 & 0x3f) != cc3 || (int)(c2 & 0x3f) != cc2 || (int)(c1 & 0x3f) != cc1) return -1;
	}

	return 0;
}

static int fd_find_sector(struct fd_softc* softc, int track, int side, int sector, void* data) {
	unsigned char decoded[FD_SECTOR_RAW];
	unsigned int  i;

	for(i = 0; i + 8 < softc->raw_len; i++) {
		int t, s, hthigh, format, checksum;

		if(softc->raw[i] != 0xd5 || softc->raw[i + 1] != 0xaa || softc->raw[i + 2] != 0x96) continue;

		t	 = fd_decode(softc->raw[i + 3]);
		s	 = fd_decode(softc->raw[i + 4]);
		hthigh	 = fd_decode(softc->raw[i + 5]);
		format	 = fd_decode(softc->raw[i + 6]);
		checksum = fd_decode(softc->raw[i + 7]);

		if(t < 0 || s < 0 || hthigh < 0 || format < 0 || checksum < 0) continue;
		if(((t ^ s ^ hthigh ^ format) & 0x3f) != checksum) continue;

		t |= (hthigh & 1) << 6;

		if(t != track || s != sector || ((hthigh >> 5) & 1) != side) continue;

		{
			unsigned int j;

			for(j = i + 8; j + 4 < softc->raw_len && j < i + 96; j++) {
				int stored;

				if(softc->raw[j] != 0xd5 || softc->raw[j + 1] != 0xaa || softc->raw[j + 2] != 0xad) continue;

				stored = fd_decode(softc->raw[j + 3]);
				if(stored < 0 || stored != sector) break;

				if(j + 4 + FD_GCR_BYTES + 4 > softc->raw_len) break;
				if(fd_decode_sector(&softc->raw[j + 4], decoded) != 0) break;

				memcpy(data, decoded + FD_SECTOR_TAG, FD_SECTOR_SIZE);

				return 0;
			}
		}

		i += 7;
	}

	return -1;
}

static int fd_detect_format(struct fd_softc* softc) {
	unsigned int i;

	for(i = 0; i + 8 < softc->raw_len; i++) {
		int t, s, hthigh, format, checksum;

		if(softc->raw[i] != 0xd5 || softc->raw[i + 1] != 0xaa || softc->raw[i + 2] != 0x96) continue;

		t	 = fd_decode(softc->raw[i + 3]);
		s	 = fd_decode(softc->raw[i + 4]);
		hthigh	 = fd_decode(softc->raw[i + 5]);
		format	 = fd_decode(softc->raw[i + 6]);
		checksum = fd_decode(softc->raw[i + 7]);

		if(t < 0 || s < 0 || hthigh < 0 || format < 0 || checksum < 0) continue;
		if(s >= 12) continue;
		if(((t ^ s ^ hthigh ^ format) & 0x3f) != checksum) continue;

		return format;
	}

	return -1;
}

static int fd_read_track(struct fd_softc* softc, int track, int side) {
	softc->raw_valid = 0;

	if(iwm_read_track(softc->iwm, softc->drive, track, side, softc->raw, sizeof(softc->raw)) != 0) return -1;

	softc->raw_len	 = sizeof(softc->raw);
	softc->raw_track = track;
	softc->raw_side	 = side;
	softc->raw_valid = 1;

	return 0;
}

static int fd_map_sector(struct fd_softc* softc, unsigned int block, int* track, int* side, int* sector) {
	static const unsigned char sectors_per_track[5] = {12, 11, 10, 9, 8};
	unsigned int		   base			= 0;
	int			   t;

	for(t = 0; t < IWM_TRACKS; t++) {
		unsigned int count = sectors_per_track[t / 16] * softc->sides;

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

static int fd_transfer(struct disk* disk, unsigned int sector, void* data, int read) {
	struct fd_softc* softc = disk->device->softc;
	int		 track;
	int		 side;
	int		 track_sector;

	if(!read) return -1;
	if(sector >= softc->nsectors) return -1;
	if(fd_map_sector(softc, sector, &track, &side, &track_sector) != 0) return -1;

	if(!softc->raw_valid || softc->raw_track != track || softc->raw_side != side) {
		if(fd_read_track(softc, track, side) != 0) return -1;
	}

	return fd_find_sector(softc, track, side, track_sector, data);
}

static const struct disk_ops fd_disk_ops = {
    fd_transfer};

static int fd_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int fd_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	struct fd_softc*  softc;
	struct iwm_softc* iwm = parent->softc;
	unsigned char	  probe[FD_SECTOR_SIZE];
	int		  drive;
	int		  format;
	char		  name[8];

	self->softc = softc = malloc(sizeof(*softc));
	if(softc == NULL) return -1;

	memset(softc, 0, sizeof(*softc));

	if(!fd_gcr_ready) {
		int i;

		memset(fd_gcr_decode, 0xff, sizeof(fd_gcr_decode));
		for(i = 0; i < 64; i++) fd_gcr_decode[fd_gcr_encode[i]] = (unsigned char)i;
		fd_gcr_ready = 1;
	}

	drive = DEVICE_LOCATOR_DEFAULT(args->locators[DEVICE_LOCATOR_DRIVE], self->unit);

	if(drive < 0 || drive > 1) goto fail;

	softc->iwm   = iwm;
	softc->drive = drive;

	if(!iwm_disk_present(iwm, drive)) goto fail;
	if(iwm_motor_on(iwm, drive) != 0) goto fail;
	if(iwm_seek(iwm, drive, 0) != 0) goto fail;

	softc->raw_len = sizeof(softc->raw);

	if(fd_read_track(softc, 0, 0) != 0) goto fail;

	format = fd_detect_format(softc);
	if(format < 0) goto fail;

	softc->sides	= (format & 0x20) ? 2 : 1;
	softc->nsectors = softc->sides == 1 ? 800 : 1600;

	if(fd_find_sector(softc, 0, 0, 0, probe) != 0) goto fail;

	snprintf(name, sizeof(name), "fd%u", self->unit);

	if(diskdev_init(self, name, &fd_disk_ops, softc->nsectors, BDEV_MAJOR_DISK, CDEV_MAJOR_DISK, 1) == DEVICE_ERROR) goto fail;

	strcpy(self->desc, "<Floppy>");

	return 0;

fail:
	iwm_motor_off(iwm, drive);
	free(softc);
	self->softc = NULL;
	return -1;
}

static void fd_detach(struct device* self) {
	struct fd_softc* softc = self->softc;

	if(softc == NULL) return;

	diskdev_detach(&softc->disk);

	iwm_motor_off(softc->iwm, softc->drive);

	free(softc);
	self->softc = NULL;
}

struct device_driver fd_driver = {
    "fd",
    fd_match,
    fd_attach,
    NULL,
    fd_detach,
    NULL};
