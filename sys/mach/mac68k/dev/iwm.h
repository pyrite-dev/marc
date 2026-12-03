#ifndef __IWM_H__
#define __IWM_H__

#include <sys/bus.h>
#include <sys/mutex.h>

#include "../../../dev/fd.h"

/* Macintosh IWM register window */
#define IWM_BASE   0xdfe1ff
#define IWM_STRIDE 0x200

#define IWM_TRACKS	    80
#define IWM_TRACK_BYTES	    12288
#define IWM_MFM_TRACK_BYTES 13000
#define IWM_MFM_SECTORS	    18
#define IWM_MFM_DD_SECTORS  9
#define IWM_SECTOR_SIZE	    512

/* SWIM ISM registers, overlaid on the IWM window */
#define SWIM_DATA    0
#define SWIM_MARK    1
#define SWIM_ERROR   2
#define SWIM_PARAM   3
#define SWIM_PHASE   4
#define SWIM_SETUP   5
#define SWIM_MODE    6
#define SWIM_HANDSHK 7

/* ISM mode register */
#define SWIM_MODE_CLR_FIFO 0x01
#define SWIM_MODE_ENBL1	   0x02
#define SWIM_MODE_ENBL2	   0x04
#define SWIM_MODE_ACTION   0x08
#define SWIM_MODE_WRITE	   0x10
#define SWIM_MODE_SIDE	   0x20
#define SWIM_MODE_ALWAYS1  0x40
#define SWIM_MODE_MOTORON  0x80

/* ISM setup register: IBM/MFM data mode */
#define SWIM_SETUP_IBM_DATA 0x20

/* IWM control-register numbers (register << 9 from the base) */
#define IWM_PH0L      0
#define IWM_PH0H      1
#define IWM_PH1L      2
#define IWM_PH1H      3
#define IWM_PH2L      4
#define IWM_PH2H      5
#define IWM_PH3L      6
#define IWM_PH3H      7
#define IWM_MTR_OFF   8
#define IWM_MTR_ON    9
#define IWM_INT_DRIVE 10
#define IWM_EXT_DRIVE 11
#define IWM_Q6L	      12
#define IWM_Q6H	      13
#define IWM_Q7L	      14
#define IWM_Q7H	      15

/* Drive registers, as selected by CA2..CA0 and SEL */
#define IWM_DR_DIRTN	  0x0
#define IWM_DR_CISTN	  0x1
#define IWM_DR_STEP	  0x2
#define IWM_DR_WRTPRT	  0x3
#define IWM_DR_MOTORON	  0x4
#define IWM_DR_TKO	  0x5
#define IWM_DR_SWITCHED	  0x6
#define IWM_DR_TACH	  0x7
#define IWM_DR_RDDATA0	  0x8
#define IWM_DR_RDDATA1	  0x9
#define IWM_DR_SUPERDRIVE 0xa
#define IWM_DR_MFM	  0xb
#define IWM_DR_SIDES	  0xc
#define IWM_DR_READY	  0xd
#define IWM_DR_INSTALLED  0xe
#define IWM_DR_TWOMEG	  0xf

#define IWM_WR_TRACKUP	   0x0
#define IWM_WR_TRACKDN	   0x8
#define IWM_WR_TRACKSTEP   0x2
#define IWM_WR_MOTORON	   0x4
#define IWM_WR_CLRSWITCHED 0x9
#define IWM_WR_MFMMODE	   0xb
#define IWM_WR_MOTOROFF	   0xc
#define IWM_WR_EJECT	   0xe

struct iwm_drive {
	int track;
	int motor;
	int sides;
	int mfm;
	int spt;
};

struct iwm_softc {
	struct fd_transport transport;

	bus_space_t space;

	int		 drive;
	int		 side;
	mutex_t		 lock;
	struct iwm_drive drives[2];

	/* SWIM is currently in ISM mode */
	int ism;

	/* last raw GCR track read, shared by both drives */
	int	      cache_drive;
	int	      cache_track;
	int	      cache_side;
	int	      cache_valid;
	unsigned int  cache_len;
	/* two revolutions, so a sector split by the starting point is complete */
	unsigned char cache[IWM_TRACK_BYTES * 2];

	/* last decoded MFM track read, shared by both drives */
	int	      mfm_cache_drive;
	int	      mfm_cache_track;
	int	      mfm_cache_side;
	int	      mfm_cache_valid;
	unsigned int  mfm_cache_len;
	unsigned char mfm_marks[(IWM_MFM_TRACK_BYTES + 7) / 8];
	unsigned char mfm_cache[IWM_MFM_TRACK_BYTES];
};

#endif
