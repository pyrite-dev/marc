/*
Copyright 1987 by Digital Equipment Corporation, Maynard, Massachusetts,
and the Massachusetts Institute of Technology, Cambridge, Massachusetts.

			All Rights Reserved

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose and without fee is hereby granted,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation, and that the names of Digital or MIT not be
used in advertising or publicity pertaining to distribution of the
software without specific, written prior permission.

DIGITAL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL
DIGITAL BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.

*/
/* $XConsortium: colormapst.h,v 1.6 88/09/06 15:49:00 jim Exp $ */
#ifndef CMAPSTRUCT_H
#define CMAPSTRUCT_H 1
#include "X.h"

#include "misc.h"
#define NEED_EVENTS
#define NEED_REPLIES
#include "Xproto.h"
#include "colormap.h"
#include "window.h"
#include "screenint.h"

/* Shared color -- the color is used by AllocColorPlanes */
typedef struct
{
	unsigned short color;
	short	       refcnt;
} SHAREDCOLOR;

/* LOCO -- a local color for a PseudoColor cell. DirectColor maps always
 * use the first value (called red) in the structure.  What channel they
 * are really talking about depends on which map they are in. */
typedef struct
{
	unsigned short red, green, blue;
} LOCO;

/* SHCO -- a shared color for a PseudoColor cell. Used with AllocColorPlanes.
 * DirectColor maps always use the first value (called red) in the structure.
 * What channel they are really talking about depends on which map they
 * are in. */
typedef struct
{
	SHAREDCOLOR *red, *green, *blue;
} SHCO;

/* color map entry */
typedef struct _CMEntry {
	union {
		LOCO local;
		SHCO shco;
	} co;
	short refcnt;
	Bool  fShared;
} Entry;

/* COLORMAPs can be used for either Direct or Pseudo color.  PseudoColor
 * only needs one cell table, we arbitrarily pick red.  We keep track
 * of that table with freeRed, numPixelsRed, and clientPixelsRed */

typedef struct _ColormapRec {
	VisualPtr pVisual;
	short class;	   /* PseudoColor or DirectColor */
	long	  mid;	   /* client's name for colormap */
	ScreenPtr pScreen; /* screen map is associated with */
	short	  flags;   /* 1 = IsDefault
			    * 2 = AllAllocated */
	int	freeRed;
	int	freeGreen;
	int	freeBlue;
	int*	numPixelsRed;
	int*	numPixelsGreen;
	int*	numPixelsBlue;
	Pixel** clientPixelsRed;
	Pixel** clientPixelsGreen;
	Pixel** clientPixelsBlue;
	Entry*	red;
	Entry*	green;
	Entry*	blue;
	pointer devPriv;
} ColormapRec;

typedef struct _colorResource colorResource;

/* colormap.c */
extern int  AllocColorPlanes(int client, ColormapPtr pmap, int colors, int r, int g, int b, Bool contig, Pixel* pixels, Pixel* prmask, Pixel* pgmask, Pixel* pbmask);
extern int  FreeClientPixels(colorResource* pcr, XID fakeid);
extern int  CreateColormap(Colormap mid, ScreenPtr pScreen, VisualPtr pVisual, ColormapPtr* ppcmap, int alloc, int client);
extern int  FreeColormap(ColormapPtr pmap, Colormap mid);
extern int  TellLostMap(WindowPtr pwin, Colormap* pmid);
extern int  TellGainedMap(WindowPtr pwin, Colormap* pmid);
extern int  CopyColormapAndFree(Colormap mid, ColormapPtr pSrc, int client);
extern int  AllocColor(ColormapPtr pmap, unsigned short* pred, unsigned short* pgreen, unsigned short* pblue, Pixel* pPix, int client);
extern int  FindColor(ColormapPtr pmap, EntryPtr pentFirst, int size, xrgb* prgb, Pixel* pPixel, int channel, int client, int (*comp)(EntryPtr, xrgb*));
extern int  FreeColors(ColormapPtr pmap, int client, int count, Pixel* pixels, Pixel mask);
extern void FakeAllocColor(ColormapPtr pmap, xColorItem* item);
extern void FakeFreeColor(ColormapPtr pmap, Pixel pixel);
extern int  QueryColors(ColormapPtr pmap, int count, Pixel* ppixIn, xrgb* prgbList);
extern int  AllocColorCells(int client, ColormapPtr pmap, int colors, int planes, Bool contig, Pixel* ppix, Pixel* masks);
extern int  StoreColors(ColormapPtr pmap, int count, xColorItem* defs);
extern int  IsMapInstalled(Colormap map, WindowPtr pWin);

#endif /* COLORMAP_H */
