#ifndef __MACHINE_MAC_HW_H__
#define __MACHINE_MAC_HW_H__

/* low memory globals maintained by the Mac ROM */
#define MAC_MEMTOP    (*(volatile unsigned int*)0x0108)	  /* end of RAM */
#define MAC_SCRNBASE  (*(volatile unsigned int*)0x0824)	  /* main screen buffer */
#define MAC_SCREENROW (*(volatile unsigned short*)0x0106) /* row bytes of screen buffer */
#define MAC_ROMBASE   (*(volatile unsigned int*)0x02ae)	  /* ROM base address */

#define MAC_VIDEO_RESERVE 0xd900

/* VIA 6522 (Macintosh Plus) */
#define MAC_VIA_BASE 0xefe1fe
#define MAC_VIA(n)   (*(volatile unsigned char*)(MAC_VIA_BASE + 512 * (n)))

/* VIA 6522 (Macintosh II) */
#define MACII_VIA1_BASE 0x50f00000
#define MACII_VIA2_BASE 0x50f02000
#define MACII_VIA1(n)	(*(volatile unsigned char*)(MACII_VIA1_BASE + 512 * (n)))
#define MACII_VIA2(n)	(*(volatile unsigned char*)(MACII_VIA2_BASE + 512 * (n)))

#endif
