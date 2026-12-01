#ifndef __IWM_H__
#define __IWM_H__

#include <sys/bus.h>
#include <sys/mutex.h>

#include "../../../dev/fd.h"

/* Macintosh IWM register window */
#define IWM_BASE   0xdfe1ff
#define IWM_STRIDE 0x200

#define IWM_TRACKS	80
#define IWM_TRACK_BYTES 12288
#define IWM_SECTOR_SIZE 512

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
#define IWM_DR_PRESENTHD  0xf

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
};

struct iwm_softc {
	struct fd_transport transport;

	bus_space_t space;

	int		 drive;
	int		 side;
	mutex_t		 lock;
	struct iwm_drive drives[2];

	/* last raw track read, shared by both drives */
	int	      cache_drive;
	int	      cache_track;
	int	      cache_side;
	int	      cache_valid;
	unsigned int  cache_len;
	unsigned char cache[IWM_TRACK_BYTES];
};

#endif
