/************************************************************
Copyright 1987 by Sun Microsystems, Inc. Mountain View, CA.

		    All Rights Reserved

Permission  to  use,  copy,  modify,  and  distribute   this
software  and  its documentation for any purpose and without
fee is hereby granted, provided that the above copyright no-
tice  appear  in all copies and that both that copyright no-
tice and this permission notice appear in  supporting  docu-
mentation,  and  that the names of Sun or MIT not be used in
advertising or publicity pertaining to distribution  of  the
software  without specific prior written permission. Sun and
M.I.T. make no representations about the suitability of this
software for any purpose. It is provided "as is" without any
express or implied warranty.

SUN DISCLAIMS ALL WARRANTIES WITH REGARD TO  THIS  SOFTWARE,
INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FIT-
NESS FOR A PARTICULAR PURPOSE. IN NO EVENT SHALL SUN BE  LI-
ABLE  FOR  ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE,  DATA  OR
PROFITS,  WHETHER  IN  AN  ACTION OF CONTRACT, NEGLIGENCE OR
OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION  WITH
THE USE OR PERFORMANCE OF THIS SOFTWARE.

********************************************************/

#include "X.h"
#include "pixmap.h"
#include "region.h"
#include "gc.h"
#include "colormap.h"
#include "miscstruct.h"
#include "servermd.h"
#include "mfb.h"
#include "mi.h"
#include "window.h"
#include "font.h"
#include "Xproto.h"

extern Bool cfbScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize, int dpix, int dpiy, int width);
extern Bool cfbCreateWindow(WindowPtr pWin);
extern Bool cfbPositionWindow(WindowPtr pWin, int x, int y);
extern Bool cfbChangeWindowAttributes(WindowPtr pWin, unsigned long mask);
extern Bool cfbMapWindow(WindowPtr pWindow);
extern Bool cfbUnmapWindow(WindowPtr pWindow);
extern Bool cfbDestroyWindow(WindowPtr pWin);

extern Bool cfbCreateGC(GCPtr pGC);

extern PixmapPtr cfbCreatePixmap(ScreenPtr pScreen, int width, int height, int depth);
extern Bool	 cfbDestroyPixmap(PixmapPtr pPixmap);

extern void cfbCopyWindow(WindowPtr pWin, DDXPointRec ptOldOrg, RegionPtr prgnSrc);
extern void cfbPaintWindow(WindowPtr pWin, RegionPtr pRegion, int what);

extern void	 miPolyFillRect(DrawablePtr pDrawable, GCPtr pGC, int nrectFill, xRectangle* prectInit);
extern void	 cfbPolyFillRect(DrawablePtr pDrawable, GCPtr pGC, int nrectFill, xRectangle* prectInit);
extern void	 miPolyFillArc(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 cfbZeroPolyArcSS8Copy(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 cfbZeroPolyArcSS8Xor(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 cfbZeroPolyArcSS8General(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 cfbLineSS(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pptInit);
extern void	 cfbLineSD(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pptInit);
extern void	 cfbSegmentSS(DrawablePtr pDrawable, GCPtr pGC, int nseg, xSegment* pSeg);
extern void	 cfbSegmentSD(DrawablePtr pDrawable, GCPtr pGC, int nseg, xSegment* pSeg);
extern void	 cfb8LineSS1Rect(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pptInit);
extern void	 cfb8SegmentSS1Rect(DrawablePtr pDrawable, GCPtr pGC, int nseg, xSegment* pSegInit);
extern RegionPtr cfbCopyPlane(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty, unsigned long bitPlane);
extern void	 cfbPolyFillArcSolidCopy(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 cfbPolyFillArcSolidXor(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 cfbPolyFillArcSolidGeneral(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern RegionPtr cfbCopyArea(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty);
extern void	 cfbFillPoly1RectCopy(DrawablePtr pDrawable, GCPtr pGC, int shape, int mode, int count, DDXPointPtr ptsIn);
extern void	 cfbFillPoly1RectGeneral(DrawablePtr pDrawable, GCPtr pGC, int shape, int mode, int count, DDXPointPtr ptsIn);

extern void cfbPushPixels8(GCPtr pGC, PixmapPtr pBitmap, DrawablePtr pDrawable, int dx, int dy, int xOrg, int yOrg);
extern void cfbSetSpans(DrawablePtr pDrawable, GCPtr pGC, unsigned int* psrc, DDXPointPtr ppt, int* pwidth, int nspans, int fSorted);
extern void cfbGetSpans(DrawablePtr pDrawable, int wMax, DDXPointPtr ppt, int* pwidth, int nspans, unsigned int* pdstStart);
extern void cfbSolidSpansCopy(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfbSolidSpansXor(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfbSolidSpansGeneral(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfbUnnaturalTileFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfbUnnaturalStippleFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfbTile32FSCopy(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfbTile32FSGeneral(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfb8Stipple32FS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfb8OpaqueStipple32FS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void cfbFillBoxTileOdd(DrawablePtr pDrawable, int n, BoxPtr rects, PixmapPtr tile, int xrot, int yrot);
extern void cfbFillBoxTile32(DrawablePtr pDrawable, int nBox, BoxPtr pBox, PixmapPtr tile);
extern void cfbFillBoxSolid(DrawablePtr pDrawable, int nBox, BoxPtr pBox, unsigned long pixel);

extern void cfbTEGlyphBlt(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void cfbTEGlyphBlt8(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void cfbPolyGlyphBlt8(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void cfbPolyGlyphRop8(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void cfbImageGlyphBlt8(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);

extern void cfbSaveAreas(PixmapPtr pPixmap, RegionPtr prgnSave, int xorg, int yorg);
extern void cfbRestoreAreas(PixmapPtr pPixmap, RegionPtr prgnRestore, int xorg, int yorg);

/* included from mfb.h; we can't include mfb.h directly because of other
 * conflicts */
extern void	 mfbPushPixels(GCPtr pGC, PixmapPtr pBitMap, DrawablePtr pDrawable, int dx, int dy, int xOrg, int yOrg);
extern void	 mfbSetSpans(DrawablePtr pDrawable, GCPtr pGC, unsigned int* psrc, DDXPointPtr ppt, int* pwidth, int nspans, int fSorted);
extern void	 mfbGetSpans(DrawablePtr pDrawable, int wMax, DDXPointPtr ppt, int* pwidth, int nspans, unsigned int* pdstStart);
extern void	 mfbUnnaturalTileFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern void	 mfbUnnaturalStippleFS(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted);
extern Bool	 mfbRealizeFont(ScreenPtr pscr, FontPtr pFont);
extern Bool	 mfbUnrealizeFont(ScreenPtr pscr, FontPtr pFont);
extern void	 mfbQueryBestSize(int class, short* pwidth, short* pheight, ScreenPtr pScreen);
extern RegionPtr mfbPixmapToRegion(PixmapPtr pPix);
extern void	 mfbCopyRotatePixmap(PixmapPtr psrcPix, PixmapPtr* ppdstPix, int xrot, int yrot);

extern PixmapPtr cfbCopyPixmap(PixmapPtr pSrc);
extern void	 miPolyArc(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);

extern void	 cfbPutImage(DrawablePtr pDraw, GCPtr pGC, int depth, int x, int y, int w, int h, int leftPad, unsigned int format, char* pImage);
extern void	 cfbGetImage(DrawablePtr pDrawable, int sx, int sy, int w, int h, unsigned int format, unsigned long planeMask, pointer pdstLine);
extern RegionPtr miCopyArea(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int xIn, int yIn, int widthSrc, int heightSrc, int xOut, int yOut);
extern RegionPtr miCopyPlane(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty, unsigned long bitPlane);
extern void	 cfbPolyPoint(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, xPoint* pptInit);
extern void	 miPushPixels(GCPtr pGC, PixmapPtr pBitMap, DrawablePtr pDrawable, int dx, int dy, int xOrg, int yOrg);

#ifdef STATIC_COLOR
extern void cfbInstallColormap(ColormapPtr pmap);
extern void cfbUninstallColormap(ColormapPtr pmap);
extern int  cfbListInstalledColormaps(ScreenPtr pScreen, Colormap* pmaps);
#endif
extern void cfbResolveColor(unsigned short* pred, unsigned short* pgreen, unsigned short* pblue, VisualPtr pVisual);
extern Bool cfbInitializeColormap(ColormapPtr pmap);
extern Bool cfbCreateDefColormap(ScreenPtr pScreen);

extern void cfbCopyRotatePixmap(PixmapPtr psrcPix, PixmapPtr* ppdstPix, int xrot, int yrot);
extern void cfbYRotatePixmap(PixmapPtr pPix, int rh);
extern void cfbXRotatePixmap(PixmapPtr pPix, int rw);
extern void cfbPadPixmap(PixmapPtr pPixmap);

/*
   private filed of pixmap
   pixmap.devPrivate = (unsigned int *)pointer_to_bits
   pixmap.devKind = width_of_pixmap_in_bytes
*/

extern int cfbGCPrivateIndex;
extern int cfbWindowPrivateIndex;

/* private field of GC */
typedef struct {
	unsigned char rop; /* special case rop values */
	/* next two values unused in cfb, included for compatibility with mfb */
	unsigned char ropOpStip; /* rop for opaque stipple */
	/* this value is ropFillArea in mfb, usurped for cfb */
	unsigned char oneRect;	   /*  drawable has one clip rect */
	unsigned      fExpose : 1; /* callexposure handling ? */
	unsigned      freeCompClip : 1;
	PixmapPtr     pRotatedPixmap;
	RegionPtr     pCompositeClip; /* FREE_CC or REPLACE_CC */
	unsigned long xor, and;	      /* reduced rop values */
} cfbPrivGC;

typedef cfbPrivGC* cfbPrivGCPtr;

#define cfbGetGCPrivate(pGC) ((cfbPrivGCPtr)(pGC)->devPrivates[cfbGCPrivateIndex].ptr)

/* way to carry RROP info around */
typedef struct {
	unsigned char rop;
	unsigned long xor, and;
} cfbRRopRec, *cfbRRopPtr;

struct _GCOps;
extern void cfbDoBitblt(DrawablePtr pSrc, DrawablePtr pDst, int alu,
			RegionPtr prgnDst, DDXPointPtr pptSrc, unsigned long planemask);
extern void cfbDoBitbltCopy(DrawablePtr pSrc, DrawablePtr pDst, int alu, RegionPtr prgnDst, DDXPointPtr pptSrc, unsigned long planemask);
extern void cfbDoBitbltXor(DrawablePtr pSrc, DrawablePtr pDst, int alu, RegionPtr prgnDst, DDXPointPtr pptSrc, unsigned long planemask);
extern void cfbDoBitbltOr(DrawablePtr pSrc, DrawablePtr pDst, int alu, RegionPtr prgnDst, DDXPointPtr pptSrc, unsigned long planemask);
extern void cfbDoBitbltGeneral(DrawablePtr pSrc, DrawablePtr pDst, int alu, RegionPtr prgnDst, DDXPointPtr pptSrc, unsigned long planemask);
extern void cfbCopyImagePlane(DrawablePtr pSrcDrawable,
			      DrawablePtr pDstDrawable, int rop, RegionPtr prgnDst,
			      DDXPointPtr pptSrc, unsigned long planemask);
extern void cfbCopyPlane8to1(DrawablePtr pSrcDrawable,
			     DrawablePtr pDstDrawable, int rop, RegionPtr prgnDst,
			     DDXPointPtr pptSrc, unsigned long planemask,
			     unsigned long bitPlane);
extern int  cfbClipPoint(int oc, int* xp, int* yp, int dx, int dy,
			 BoxPtr boxp);
extern void cfbDestroyOps(struct _GCOps* ops);
extern void cfbHorzS(int  rop, unsigned long and, unsigned long xor,
		     int* addrl, int nlwidth, int x1, int y1, int len);
extern void cfbVertS(int  rop, unsigned long and, unsigned long xor,
		     int* addrl, int nlwidth, int x1, int y1, int len);
extern void cfbBresS(int  rop, unsigned long and, unsigned long xor,
		     int* addrl, int nlwidth, int signdx, int signdy, int axis,
		     int x1, int y1, int e, int e1, int e2, int len);
extern void cfbBresD(cfbRRopPtr rrops, int* pdashIndex,
		     unsigned char* pDash, int numInDashList, int* pdashOffset,
		     int isDoubleDash, int* addrl, int nlwidth, int signdx,
		     int signdy, int axis, int x1, int y1, int e, int e1, int e2,
		     int len);
extern int  cfbReduceRasterOp(int rop, unsigned long fg,
			      unsigned long pm, unsigned long* andp, unsigned long* xorp);

/* private field of window */
typedef struct {
	unsigned char  fastBorder; /* non-zero if border is 32 bits wide */
	unsigned char  fastBackground;
	unsigned short unused; /* pad for alignment with Sun compiler */
	DDXPointRec    oldRotate;
	PixmapPtr      pRotatedBackground;
	PixmapPtr      pRotatedBorder;
} cfbPrivWin;

/* Common macros for extracting drawing information */

#define cfbGetTypedWidth(pDrawable, wtype) ( \
    (((pDrawable)->type == DRAWABLE_WINDOW) ? (int)(((PixmapPtr)((pDrawable)->pScreen->devPrivate))->devKind) : (int)(((PixmapPtr)pDrawable)->devKind)) / sizeof(wtype))

#define cfbGetByteWidth(pDrawable) cfbGetTypedWidth(pDrawable, unsigned char)

#define cfbGetLongWidth(pDrawable) cfbGetTypedWidth(pDrawable, unsigned long)

#define cfbGetTypedWidthAndPointer(pDrawable, width, pointer, wtype, ptype) \
	{ \
		PixmapPtr _pPix; \
		if((pDrawable)->type == DRAWABLE_WINDOW) \
			_pPix = (PixmapPtr)(pDrawable)->pScreen->devPrivate; \
		else \
			_pPix = (PixmapPtr)(pDrawable); \
		(pointer) = (ptype*)_pPix->devPrivate.ptr; \
		(width)	  = ((int)_pPix->devKind) / sizeof(wtype); \
	}

#define cfbGetByteWidthAndPointer(pDrawable, width, pointer) \
	cfbGetTypedWidthAndPointer(pDrawable, width, pointer, unsigned char, unsigned char)

#define cfbGetLongWidthAndPointer(pDrawable, width, pointer) \
	cfbGetTypedWidthAndPointer(pDrawable, width, pointer, unsigned long, unsigned long)

#define cfbGetWindowTypedWidthAndPointer(pWin, width, pointer, wtype, ptype) \
	{ \
		PixmapPtr _pPix = (PixmapPtr)(pWin)->drawable.pScreen->devPrivate; \
		(pointer)	= (ptype*)_pPix->devPrivate.ptr; \
		(width)		= ((int)_pPix->devKind) / sizeof(wtype); \
	}

#define cfbGetWindowLongWidthAndPointer(pWin, width, pointer) \
	cfbGetWindowTypedWidthAndPointer(pWin, width, pointer, unsigned long, unsigned long)

#define cfbGetWindowByteWidthAndPointer(pWin, width, pointer) \
	cfbGetWindowTypedWidthAndPointer(pWin, width, pointer, unsigned char, unsigned char)

/* Macros which handle a coordinate in a single */

/* Most compilers will convert divide by 65536 into a shift, if signed
 * shifts exist.  If your machine does arithmetic shifts and your compiler
 * can't get it right, add to this line.
 */

/* mips compiler - what a joke - it CSEs the 65536 constant into a reg
 * forcing as to use div instead of shift.  Let's be explicit.
 */

#if defined(mips) || defined(sparc)
#define GetHighWord(x) (((int)(x)) >> 16)
#else
#define GetHighWord(x) (((int)(x)) / 65536)
#endif

#if IMAGE_BYTE_ORDER == MSBFirst
#define intToCoord(i, x, y) (((x) = GetHighWord(i)), ((y) = (int)((short)(i))))
#define coordToInt(x, y)    (((x) << 16) | (y))
#define intToX(i)	    (GetHighWord(i))
#define intToY(i)	    ((int)((short)i))
#else
#define intToCoord(i, x, y) (((x) = (int)((short)(i))), ((y) = GetHighWord(i)))
#define coordToInt(x, y)    (((y) << 16) | (x))
#define intToX(i)	    ((int)((short)(i)))
#define intToY(i)	    (GetHighWord(i))
#endif
