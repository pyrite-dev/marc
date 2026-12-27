/* $XConsortium: scrnintstr.h,v 5.12 91/05/13 23:44:14 rws Exp $ */
/***********************************************************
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

******************************************************************/
#ifndef SCREENINTSTRUCT_H
#define SCREENINTSTRUCT_H

#include "screenint.h"
#include "miscstruct.h"
#include "region.h"
#include "pixmap.h"
#include "gc.h"
#include "colormap.h"
#include "window.h"
#include "validate.h"
#include "cursor.h"
#include "dixfont.h"

typedef struct _PixmapFormat {
	unsigned char depth;
	unsigned char bitsPerPixel;
	unsigned char scanlinePad;
} PixmapFormatRec;

typedef struct _Visual {
	unsigned long vid;
	short class;
	short bitsPerRGBValue;
	short ColormapEntries;
	short nplanes; /* = log2 (ColormapEntries). This does not
			* imply that the screen has this many planes.
			* it may have more or fewer */
	unsigned long redMask, greenMask, blueMask;
	int	      offsetRed, offsetGreen, offsetBlue;
} VisualRec;

typedef struct _Depth {
	unsigned char  depth;
	short	       numVids;
	unsigned long* vids; /* block of visual ids for this depth */
} DepthRec;

typedef struct _Screen {
	int	      myNum; /* index of this instance in Screens[] */
	ATOM	      id;
	short	      width, height;
	short	      mmWidth, mmHeight;
	short	      numDepths;
	unsigned char rootDepth;
	DepthPtr      allowedDepths;
	unsigned long rootVisual;
	unsigned long defColormap;
	short	      minInstalledCmaps, maxInstalledCmaps;
	char	      backingStoreSupport, saveUnderSupport;
	unsigned long whitePixel, blackPixel;
	unsigned long rgf; /* array of flags; she's -- HUNGARIAN */
	GCPtr	      GCperDepth[MAXFORMATS + 1];
	/* next field is a stipple to use as default in
	   a GC.  we don't build default tiles of all depths
	   because they are likely to be of a color
	   different from the default fg pixel, so
	   we don't win anything by building
	   a standard one.
	*/
	PixmapPtr PixmapPerDepth[1];
	pointer	  devPrivate;
	short	  numVisuals;
	VisualPtr visuals;
	int	  WindowPrivateLen;
	unsigned* WindowPrivateSizes;
	unsigned  totalWindowSize;
	int	  GCPrivateLen;
	unsigned* GCPrivateSizes;
	unsigned  totalGCSize;

	/* Random screen procedures */

	Bool (*CloseScreen)(int, ScreenPtr);							 /* index, pScreen */
	void (*QueryBestSize)(int, short*, short*, ScreenPtr);					 /* class, pwidth, pheight, pScreen */
	Bool (*SaveScreen)(ScreenPtr, int);							 /* pScreen, on */
	void (*GetImage)(DrawablePtr, int, int, int, int, unsigned int, unsigned long, pointer); /* pDrawable, sx, sy, w, h, format,
												  * planemask, pdestbits */
	void (*GetSpans)(DrawablePtr, int, DDXPointPtr, int*, int, unsigned int*);		 /* pDrawable, wMax, ppt, pwidth,
												  * nspans, pdstbits */
	void (*PointerNonInterestBox)(ScreenPtr, BoxPtr);					 /* pScr, BoxPtr */

	void (*SourceValidate)(DrawablePtr, int, int, int, int); /* pDrawable, x, y, w, h */

	/* Window Procedures */

	Bool (*CreateWindow)(WindowPtr);							  /* pWin */
	Bool (*DestroyWindow)(WindowPtr);							  /* pWin */
	Bool (*PositionWindow)(WindowPtr, int, int);						  /* pWin, x, y */
	Bool (*ChangeWindowAttributes)(WindowPtr, unsigned long);				  /* pWin, mask */
	Bool (*RealizeWindow)(WindowPtr);							  /* pWin */
	Bool (*UnrealizeWindow)(WindowPtr);							  /* pWin */
	int (*ValidateTree)(WindowPtr, WindowPtr, VTKind);					  /* pParent, pChild, kind */
	void (*PostValidateTree)(WindowPtr, WindowPtr, VTKind);					  /* pParent, pChild, kind */
	void (*WindowExposures)(WindowPtr, RegionPtr, RegionPtr);				  /* pWin: WindowPtr, pRegion: RegionPtr */
	void (*PaintWindowBackground)(WindowPtr, RegionPtr, int);				  /* pWin, pRgn, which */
	void (*PaintWindowBorder)(WindowPtr, RegionPtr, int);					  /* pWin, pRgn, which */
	void (*CopyWindow)(WindowPtr, DDXPointRec, RegionPtr);					  /* pWin, oldPt, pOldRegion */
	void (*ClearToBackground)(WindowPtr, short, short, unsigned short, unsigned short, Bool); /* pWin, x,y,w,h, sendExpose */
	void (*ClipNotify)(WindowPtr, int, int);						  /* pWin, dx, dy */

	/* Pixmap procedures */

	PixmapPtr (*CreatePixmap)(ScreenPtr, int, int, int); /* pScreen, width, height, depth */
	Bool (*DestroyPixmap)(PixmapPtr);		     /* pPixmap */

	/* Backing store procedures */

	void (*SaveDoomedAreas)(WindowPtr, RegionPtr, int, int);					 /* pWin, pRegion, dx, dy */
	RegionPtr (*RestoreAreas)(WindowPtr, RegionPtr);						 /* pWin, pRegion */
	void (*ExposeCopy)(WindowPtr, DrawablePtr, GCPtr, RegionPtr, int, int, int, int, unsigned long); /* pSrc, pDst, pGC, pRegion, */
													 /* srcx, srcy, dstx, dsty, plane */
	RegionPtr (*TranslateBackingStore)(WindowPtr, int, int, RegionPtr, int, int);			 /* pWin, dx, dy, pOldClip */
	RegionPtr (*ClearBackingStore)(WindowPtr, int, int, int, int, Bool);				 /* pWin, x, y, w, h, sendExpose */
	void (*DrawGuarantee)(WindowPtr, GCPtr, int);							 /* pWin, pGC, guarantee */

	/* Font procedures */

	Bool (*RealizeFont)(ScreenPtr, FontPtr);   /* pScr, pFont */
	Bool (*UnrealizeFont)(ScreenPtr, FontPtr); /* pScr, pFont */

	/* Cursor Procedures */
	void (*ConstrainCursor)(ScreenPtr, BoxPtr);		    /* pScr, BoxPtr */
	void (*CursorLimits)(ScreenPtr, CursorPtr, BoxPtr, BoxPtr); /* pScr, pCurs, BoxPtr, BoxPtr */
	Bool (*DisplayCursor)(ScreenPtr, CursorPtr);		    /* pScr, pCurs */
	Bool (*RealizeCursor)(ScreenPtr, CursorPtr);		    /* pScr, pCurs */
	Bool (*UnrealizeCursor)(ScreenPtr, CursorPtr);		    /* pScr, pCurs */
	void (*RecolorCursor)(ScreenPtr, CursorPtr, Bool);	    /* pScr, pCurs, displayed */
	Bool (*SetCursorPosition)(ScreenPtr, int, int, Bool);	    /* pScr, x, y */

	/* GC procedures */

	Bool (*CreateGC)(GCPtr); /* pGC */

	/* Colormap procedures */

	Bool (*CreateColormap)(ColormapPtr);						    /* pcmap */
	void (*DestroyColormap)(ColormapPtr);						    /* pcmap */
	void (*InstallColormap)(ColormapPtr);						    /* pcmap */
	void (*UninstallColormap)(ColormapPtr);						    /* pcmap */
	int (*ListInstalledColormaps)(ScreenPtr, Colormap*);				    /* pScreen, pmaps */
	void (*StoreColors)(ColormapPtr, int, xColorItem*);				    /* pmap, ndef, pdef */
	void (*ResolveColor)(unsigned short*, unsigned short*, unsigned short*, VisualPtr); /* preg, pgreen, pblue */

	/* Region procedures */

	RegionPtr (*RegionCreate)(BoxPtr, int);				 /* rect, size */
	void (*RegionInit)(RegionPtr, BoxPtr, int);			 /* pRegion, rect, size */
	Bool (*RegionCopy)(RegionPtr, RegionPtr);			 /* dstrgn, srcrgn */
	void (*RegionDestroy)(RegionPtr);				 /* pRegion */
	void (*RegionUninit)(RegionPtr);				 /* pRegion */
	Bool (*Intersect)(RegionPtr, RegionPtr, RegionPtr);		 /* newReg, reg1, reg2 */
	Bool (*Union)(RegionPtr, RegionPtr, RegionPtr);			 /* newReg, reg1, reg2 */
	Bool (*Subtract)(RegionPtr, RegionPtr, RegionPtr);		 /* regD, regM, regS */
	Bool (*Inverse)(RegionPtr, RegionPtr, BoxPtr);			 /* newReg, reg1, invRect */
	void (*RegionReset)(RegionPtr, BoxPtr);				 /* pRegion, pBox */
	void (*TranslateRegion)(RegionPtr, int, int);			 /* pRegion, x, y */
	int (*RectIn)(RegionPtr, BoxPtr);				 /* pRegion, pRect */
	Bool (*PointInRegion)(RegionPtr, int, int, BoxPtr);		 /* pRegion, x, y, pBox */
	Bool (*RegionNotEmpty)(RegionPtr);				 /* pRegion: RegionPtr */
	void (*RegionEmpty)(RegionPtr);					 /* pRegion: RegionPtr */
	BoxPtr (*RegionExtents)(RegionPtr);				 /* pRegion: RegionPtr */
	Bool (*RegionAppend)(RegionPtr, RegionPtr);			 /* pRegion, pRegion */
	Bool (*RegionValidate)(RegionPtr, Bool*);			 /* pRegion, pOverlap */
	RegionPtr (*BitmapToRegion)(PixmapPtr);				 /* PixmapPtr */
	RegionPtr (*RectsToRegion)(int, xRectangle*, int);		 /* nrects, pRects, ordering */
	void (*SendGraphicsExpose)(ClientPtr, RegionPtr, XID, int, int); /* client, rgn, draw, major, minor */

	/* os layer procedures */
	void (*BlockHandler)(int, pointer, pointer, pointer); /* data: pointer */
	void (*WakeupHandler)(int, pointer, int, pointer);    /* data: pointer */
	pointer blockData;
	pointer wakeupData;

	/* anybody can get a piece of this array */
	DevUnion* devPrivates;
} ScreenRec;

#ifndef DIX_H
typedef
#endif
    struct _ScreenInfo {
	int imageByteOrder;
	int bitmapScanlineUnit;
	int bitmapScanlinePad;
	int bitmapBitOrder;
	int numPixmapFormats;
	PixmapFormatRec
		  formats[MAXFORMATS];
	int	  arraySize;
	int	  numScreens;
	ScreenPtr screens[MAXSCREENS];
}
#ifndef DIX_H
ScreenInfo
#endif
    ;

extern ScreenInfo screenInfo;

extern int  AllocateWindowPrivateIndex(void);
extern int  AllocateGCPrivateIndex(void);
extern Bool AllocateWindowPrivate(ScreenPtr pScreen, int index, unsigned amount);
extern Bool AllocateGCPrivate(ScreenPtr pScreen, int index, unsigned amount);

#endif /* SCREENINTSTRUCT_H */
