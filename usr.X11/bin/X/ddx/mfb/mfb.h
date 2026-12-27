/* Combined Purdue/PurduePlus patches, level 2.0, 1/17/89 */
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
/* $XConsortium: mfb.h,v 5.15 91/04/10 11:43:42 keith Exp $ */
/* Monochrome Frame Buffer definitions
   written by drewry, september 1986
*/
#include "X.h"
#include "pixmap.h"
#include "region.h"
#include "gc.h"
#include "colormap.h"
#include "miscstruct.h"
#include "mibstore.h"
#include "mi.h"
#include "window.h"
#include "font.h"
#include "Xproto.h"

extern int InverseAlu[];

extern Bool mfbScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize, int dpix, int dpiy, int width);
extern Bool mfbCloseScreen(int index, ScreenPtr pScreen);
extern Bool mfbCreateDefColormap(ScreenPtr pScreen);
extern void mfbQueryBestSize(int class, short* pwidth, short* pheight, ScreenPtr pScreen);
extern Bool mfbCreateWindow(WindowPtr pWin);
extern Bool mfbPositionWindow(WindowPtr pWin, int x, int y);
extern Bool mfbChangeWindowAttributes(WindowPtr pWin, unsigned long mask);
extern Bool mfbMapWindow(WindowPtr pWindow);
extern Bool mfbUnmapWindow(WindowPtr pWindow);
extern Bool mfbDestroyWindow(WindowPtr pWin);

extern Bool mfbRealizeFont(ScreenPtr pscr, FontPtr pFont);
extern Bool mfbUnrealizeFont(ScreenPtr pscr, FontPtr pFont);
extern Bool mfbCreateGC(GCPtr pGC);
extern int  mfbReduceRop(unsigned char alu, Pixel src);

extern void mfbValidateGC(GCPtr pGC, Mask changes, DrawablePtr pDrawable);
extern void mfbChangeGC(GCPtr pGC, BITS32 mask);
extern void mfbCopyGC(GCPtr pGCSrc, Mask changes, GCPtr pGCDst);
extern void mfbDestroyGC(GCPtr pGC);
extern void mfbChangeClip(GCPtr pGC, int type, pointer pvalue, int nrects);
extern void mfbDestroyClip(GCPtr pGC);
extern void mfbCopyClip(GCPtr pgcDst, GCPtr pgcSrc);

extern PixmapPtr mfbCreatePixmap(ScreenPtr pScreen, int width, int height, int depth);
extern Bool	 mfbDestroyPixmap(PixmapPtr pPixmap);

extern void mfbCopyWindow(WindowPtr pWin, DDXPointRec ptOldOrg, RegionPtr prgnSrc);

extern void mfbSaveAreas(PixmapPtr pPixmap, RegionPtr prgnSave, int xorg, int yorg);
extern void mfbRestoreAreas(PixmapPtr pPixmap, RegionPtr prgnRestore, int xorg, int yorg);

/* window painter */
extern void mfbPaintWindow(WindowPtr pWin, RegionPtr pRegion, int what);

/* rectangle painters */
extern void mfbSolidWhiteArea(DrawablePtr pDraw, int nbox, BoxPtr pbox, int alu, PixmapPtr nop);
extern void mfbStippleWhiteArea(DrawablePtr pDraw, int nbox, BoxPtr pbox, int alu, PixmapPtr pstipple);
extern void mfbSolidBlackArea(DrawablePtr pDraw, int nbox, BoxPtr pbox, int alu, PixmapPtr nop);
extern void mfbStippleBlackArea(DrawablePtr pDraw, int nbox, BoxPtr pbox, int alu, PixmapPtr pstipple);
extern void mfbSolidInvertArea(DrawablePtr pDraw, int nbox, BoxPtr pbox, int alu, PixmapPtr nop);
extern void mfbStippleInvertArea(DrawablePtr pDraw, int nbox, BoxPtr pbox, int alu, PixmapPtr pstipple);
extern void mfbTileArea32(DrawablePtr pDraw, int nbox, BoxPtr pbox, int alu, PixmapPtr ptile);

extern void	 mfbPolyFillRect(DrawablePtr pDrawable, GCPtr pGC, int nrectFill, xRectangle* prectInit);
extern RegionPtr mfbCopyArea(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty);
extern void	 mfbPolyPoint(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, xPoint* pptInit);
extern RegionPtr mfbCopyPlane(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty, unsigned long plane);
extern void	 mfbPolyFillArcSolid(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);

extern void mfbSetSpans(DrawablePtr pDrawable, GCPtr pGC, unsigned int* psrc, DDXPointPtr ppt, int* pwidth, int nspans, int fSorted);
extern void mfbGetSpans(DrawablePtr pDrawable, int wMax, DDXPointPtr ppt, int* pwidth, int nspans, unsigned int* pdstStart);
extern void mfbWhiteSolidFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbBlackSolidFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbInvertSolidFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbWhiteStippleFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbBlackStippleFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbInvertStippleFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbTileFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbUnnaturalTileFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void mfbUnnaturalStippleFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);

extern void mfbGetImage(DrawablePtr pDrawable, int sx, int sy, int w, int h, unsigned int format, unsigned long planeMask, pointer pdstLine);
extern void mfbPutImage(DrawablePtr dst, GCPtr pGC, int depth, int x, int y, int w, int h, int leftPad, unsigned int format, char* pImage);

extern void mfbLineSS(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pptInit); /* solid single-pixel wide line */
												 /* calls mfb{Bres|Horz|Vert}S() */
extern void	 mfbLineSD(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pptInit);
extern void	 mfbSegmentSS(DrawablePtr pDrawable, GCPtr pGC, int nseg, xSegment* pSeg);
extern void	 mfbSegmentSD(DrawablePtr pDrawable, GCPtr pGC, int nseg, xSegment* pSeg);
extern void	 mfbZeroPolyArcSS(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern PixmapPtr mfbCopyPixmap(PixmapPtr pSrc);
extern RegionPtr mfbPixmapToRegion(PixmapPtr pPix);
extern void	 mfbSolidPP(GCPtr pGC, PixmapPtr pBitMap, DrawablePtr pDrawable, int dx, int dy, int xOrg, int yOrg);
extern void	 mfbPushPixels(GCPtr pGC, PixmapPtr pBitMap, DrawablePtr pDrawable, int dx, int dy, int xOrg, int yOrg);

/* text for glyphs <= 32 bits wide */
extern void mfbImageGlyphBltWhite(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void mfbImageGlyphBltBlack(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void mfbPolyGlyphBltWhite(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void mfbPolyGlyphBltBlack(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void mfbPolyGlyphBltInvert(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);

/* text for terminal emulator fonts */
extern void mfbTEGlyphBltWhite(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase); /* fg = 1, bg = 0 */
extern void mfbTEGlyphBltBlack(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase); /* fg = 0, bg = 1 */

extern int  mfbListInstalledColormaps(ScreenPtr pScreen, Colormap* pmaps);
extern void mfbInstallColormap(ColormapPtr pmap);
extern void mfbUninstallColormap(ColormapPtr pmap);
extern Bool mfbCreateColormap(ColormapPtr pMap);
extern void mfbDestroyColormap(ColormapPtr pMap);
extern void mfbResolveColor(unsigned short* pred, unsigned short* pgreen, unsigned short* pblue, VisualPtr pVisual);

extern void mfbCopyRotatePixmap(PixmapPtr psrcPix, PixmapPtr* ppdstPix, int xrot, int yrot);
extern void mfbYRotatePixmap(PixmapPtr pPix, int rh);
extern void mfbXRotatePixmap(PixmapPtr pPix, int rw);
extern void mfbPadPixmap(PixmapPtr pPixmap);

/*
   private filed of pixmap
   pixmap.devPrivate = (unsigned int *)pointer_to_bits
   pixmap.devKind = width_of_pixmap_in_bytes

   private field of screen
   a pixmap, for which we allocate storage.  devPrivate is a pointer to
the bits in the hardware framebuffer.  note that devKind can be poked to
make the code work for framebuffers that are wider than their
displayable screen (e.g. the early vsII, which displayed 960 pixels
across, but was 1024 in the hardware.)

   private field of GC
	Freeing pCompositeClip is done based on the value of
freeCompClip; if freeCompClip is not carefully maintained, we will end
up losing storage or freeing something that isn't ours.
*/

typedef struct {
	unsigned char rop;	   /* reduction of rasterop to 1 of 3 */
	unsigned char ropOpStip;   /* rop for opaque stipple */
	unsigned char ropFillArea; /*  == alu, rop, or ropOpStip */
	unsigned      fExpose : 1; /* callexposure handling ? */
	unsigned      freeCompClip : 1;
	PixmapPtr     pRotatedPixmap;				    /* tile/stipple rotated to align */
	RegionPtr     pCompositeClip;				    /* free this based on freeCompClip
								       flag rather than NULLness */
	void (*FillArea)(DrawablePtr, int, BoxPtr, int, PixmapPtr); /* fills regions; look at the code */
} mfbPrivGC;
typedef mfbPrivGC* mfbPrivGCPtr;

extern int mfbGCPrivateIndex;	  /* index into GC private array */
extern int mfbWindowPrivateIndex; /* index into Window private array */

extern void mfbDoBitblt(DrawablePtr pSrc, DrawablePtr pDst, int alu,
			RegionPtr prgnDst, DDXPointPtr pptSrc);
extern int  mfbClipLine(BoxPtr pbox, BoxRec box, DDXPointPtr ppt1Orig,
			DDXPointPtr ppt1, DDXPointPtr ppt2, int adx, int ady,
			int signdx, int signdy, int axis, int* pclip1, int* pclip2);
extern void mfbHorzS(int rop, int* addrl, int nlwidth, int x1, int y1,
		     int len);
extern void mfbVertS(int rop, int* addrl, int nlwidth, int x1, int y1,
		     int len);
extern void mfbBresS(int rop, int* addrl, int nlwidth, int signdx,
		     int signdy, int axis, int x1, int y1, int e, int e1, int e2,
		     int len);
extern void mfbBresD(int fgrop, int bgrop, int* pdashIndex,
		     unsigned char* pDash, int numInDashList, int* pdashOffset,
		     int isDoubleDash, int* addrl, int nlwidth, int signdx,
		     int signdy, int axis, int x1, int y1, int e, int e1, int e2,
		     int len);
extern Bool mfbRegisterCopyPlaneProc(ScreenPtr pScreen,
				     RegionPtr (*proc)(DrawablePtr, DrawablePtr, GCPtr, int, int,
						       int, int, int, int, unsigned long));
extern void mfbTileArea32Copy(DrawablePtr pDraw, int nbox, BoxPtr pbox,
			      int alu, PixmapPtr ptile);
extern void mfbTileArea32General(DrawablePtr pDraw, int nbox,
				 BoxPtr pbox, int alu, PixmapPtr ptile);

/* private field of window */
typedef struct {
	unsigned char  fastBorder; /* non-zero if border tile is 32 bits wide */
	unsigned char  fastBackground;
	unsigned short unused; /* pad for alignment with Sun compiler */
	DDXPointRec    oldRotate;
	PixmapPtr      pRotatedBackground;
	PixmapPtr      pRotatedBorder;
} mfbPrivWin;

/* Common macros for extracting drawing information */

#define mfbGetTypedWidth(pDrawable, type) ( \
    (((pDrawable)->type == DRAWABLE_WINDOW) ? (int)(((PixmapPtr)((pDrawable)->pScreen->devPrivate))->devKind) : (int)(((PixmapPtr)pDrawable)->devKind)) / sizeof(type))

#define mfbGetByteWidth(pDrawable) cbGetTypedWidth(pDrawable, char)

#define mfbGetLongWidth(pDrawable) cbGetTypedWidth(pDrawable, long)

#define mfbGetTypedWidthAndPointer(pDrawable, width, pointer, wtype, ptype) \
	{ \
		PixmapPtr _pPix; \
		if((pDrawable)->type == DRAWABLE_WINDOW) \
			_pPix = (PixmapPtr)(pDrawable)->pScreen->devPrivate; \
		else \
			_pPix = (PixmapPtr)(pDrawable); \
		(pointer) = (ptype*)_pPix->devPrivate.ptr; \
		(width)	  = ((int)_pPix->devKind) / sizeof(wtype); \
	}

#define mfbGetByteWidthAndPointer(pDrawable, width, pointer) \
	mfbGetTypedWidthAndPointer(pDrawable, width, pointer, char, char)

#define mfbGetLongWidthAndPointer(pDrawable, width, pointer) \
	mfbGetTypedWidthAndPointer(pDrawable, width, pointer, unsigned long, unsigned long)

#define mfbGetWindowTypedWidthAndPointer(pWin, width, pointer, wtype, ptype) \
	{ \
		PixmapPtr _pPix = (PixmapPtr)(pWin)->drawable.pScreen->devPrivate; \
		(pointer)	= (ptype*)_pPix->devPrivate.ptr; \
		(width)		= ((int)_pPix->devKind) / sizeof(wtype); \
	}

#define mfbGetWindowLongWidthAndPointer(pWin, width, pointer) \
	mfbGetWindowTypedWidthAndPointer(pWin, width, pointer, unsigned long, unsigned long)

#define mfbGetWindowByteWidthAndPointer(pWin, width, pointer) \
	mfbGetWindowTypedWidthAndPointer(pWin, width, pointer, char, char)

/* precomputed information about each glyph for GlyphBlt code.
   this saves recalculating the per glyph information for each
box.
*/
typedef struct _pos {
	int	      xpos;  /* xposition of glyph's origin */
	int	      xchar; /* x position mod 32 */
	int	      leftEdge;
	int	      rightEdge;
	int	      topEdge;
	int	      bottomEdge;
	unsigned int* pdstBase;	  /* longword with character origin */
	int	      widthGlyph; /* width in bytes of this glyph */
} TEXTPOS;

/* reduced raster ops for mfb */
#define RROP_BLACK  GXclear
#define RROP_WHITE  GXset
#define RROP_NOP    GXnoop
#define RROP_INVERT GXinvert

/* out of clip region codes */
#define OUT_LEFT  0x08
#define OUT_RIGHT 0x04
#define OUT_ABOVE 0x02
#define OUT_BELOW 0x01

/* major axis for bresenham's line */
#define X_AXIS 0
#define Y_AXIS 1

/* macros for mfbbitblt.c, mfbfillsp.c
   these let the code do one switch on the rop per call, rather
than a switch on the rop per item (span or rectangle.)
*/

#define fnCLEAR(src, dst)	 (0)
#define fnAND(src, dst)		 (src & dst)
#define fnANDREVERSE(src, dst)	 (src & ~dst)
#define fnCOPY(src, dst)	 (src)
#define fnANDINVERTED(src, dst)	 (~src & dst)
#define fnNOOP(src, dst)	 (dst)
#define fnXOR(src, dst)		 (src ^ dst)
#define fnOR(src, dst)		 (src | dst)
#define fnNOR(src, dst)		 (~(src | dst))
#define fnEQUIV(src, dst)	 (~src ^ dst)
#define fnINVERT(src, dst)	 (~dst)
#define fnORREVERSE(src, dst)	 (src | ~dst)
#define fnCOPYINVERTED(src, dst) (~src)
#define fnORINVERTED(src, dst)	 (~src | dst)
#define fnNAND(src, dst)	 (~(src & dst))
#define fnSET(src, dst)		 (~0)

/*  Using a "switch" statement is much faster in most cases
 *  since the compiler can do a look-up table or multi-way branch
 *  instruction, depending on the architecture.  The result on
 *  A Sun 3/50 is at least 2.5 times faster, assuming a uniform
 *  distribution of RasterOp operation types.
 *
 *  However, doing some profiling on a running system reveals
 *  GXcopy is the operation over 99.5% of the time and
 *  GXxor is the next most frequent (about .4%), so we make special
 *  checks for those first.
 *
 *  Note that this requires a change to the "calling sequence"
 *  since we can't engineer a "switch" statement to have an lvalue.
 */
#define DoRop(result, alu, src, dst) \
	{ \
		if(alu == GXcopy) \
			result = fnCOPY(src, dst); \
		else if(alu == GXxor) \
			result = fnXOR(src, dst); \
		else \
			switch(alu) { \
			case GXclear: \
				result = fnCLEAR(src, dst); \
				break; \
			case GXand: \
				result = fnAND(src, dst); \
				break; \
			case GXandReverse: \
				result = fnANDREVERSE(src, dst); \
				break; \
			case GXandInverted: \
				result = fnANDINVERTED(src, dst); \
				break; \
			case GXnoop: \
				result = fnNOOP(src, dst); \
				break; \
			case GXor: \
				result = fnOR(src, dst); \
				break; \
			case GXnor: \
				result = fnNOR(src, dst); \
				break; \
			case GXequiv: \
				result = fnEQUIV(src, dst); \
				break; \
			case GXinvert: \
				result = fnINVERT(src, dst); \
				break; \
			case GXorReverse: \
				result = fnORREVERSE(src, dst); \
				break; \
			case GXcopyInverted: \
				result = fnCOPYINVERTED(src, dst); \
				break; \
			case GXorInverted: \
				result = fnORINVERTED(src, dst); \
				break; \
			case GXnand: \
				result = fnNAND(src, dst); \
				break; \
			case GXset: \
				result = fnSET(src, dst); \
				break; \
			} \
	}
