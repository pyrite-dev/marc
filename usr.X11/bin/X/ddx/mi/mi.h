/* $XConsortium: mi.h,v 1.8 92/05/17 10:33:25 rws Exp $ */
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
#ifndef MI_H
#define MI_H
#include "X.h"
#include "region.h"
#include "pixmap.h"
#include "gc.h"
#include "window.h"
#include "miscstruct.h"
#include "validate.h"
#include "dix.h"
#include "font.h"
#include "Xproto.h"
#include "scrnintstr.h"
#include "mibstore.h"

typedef struct _miDash* miDashPtr;
#define EVEN_DASH 0
#define ODD_DASH  ~0

extern void	 miPutImage(DrawablePtr pDraw, GCPtr pGC, int depth, int x, int y, int w, int h, int leftPad, unsigned int format, unsigned char* pImage);
extern void	 miGetImage(DrawablePtr pDraw, int sx, int sy, int w, int h, unsigned int format, unsigned long planeMask, pointer pdstLine);
extern RegionPtr miCopyArea(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int xIn, int yIn, int widthSrc, int heightSrc, int xOut, int yOut);
extern RegionPtr miCopyPlane(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty, unsigned long bitPlane);
extern void	 miClearToBackground(WindowPtr pWin, short x, short y, unsigned short w, unsigned short h, Bool generateExposures);
extern int	 miValidateTree(WindowPtr pParent, WindowPtr pChild, VTKind kind);
extern void	 miPolySegment(DrawablePtr pDraw, GCPtr pGC, int nseg, xSegment* pSegs);
extern void	 miPolyRectangle(DrawablePtr pDraw, GCPtr pGC, int nrects, xRectangle* pRects);
extern void	 miFillPolygon(DrawablePtr dst, GCPtr pgc, int shape, int mode, int count, DDXPointPtr pPts);
extern int	 miPolyText8(DrawablePtr pDraw, GCPtr pGC, int x, int y, int count, char* chars);
extern int	 miPolyText16(DrawablePtr pDraw, GCPtr pGC, int x, int y, int count, unsigned short* chars);
extern void	 miImageText8(DrawablePtr pDraw, GCPtr pGC, int x, int y, int count, char* chars);
extern void	 miImageText16(DrawablePtr pDraw, GCPtr pGC, int x, int y, int count, unsigned short* chars);
extern Bool	 miFillConvexPoly(DrawablePtr dst, GCPtr pgc, int count, DDXPointPtr ptsIn);
extern Bool	 miFillGeneralPoly(DrawablePtr dst, GCPtr pgc, int count, DDXPointPtr ptsIn);
extern void	 miNotMiter(void);
extern void	 miMiter(void);
extern void	 miWideLine(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pPts);
extern void	 miWideDash(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pPts);
extern void	 miPolyArc(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 miZeroPolyArc(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 miPolyFillRect(DrawablePtr pDrawable, GCPtr pGC, int nrectFill, xRectangle* prectInit);
extern void	 miPolyFillArc(DrawablePtr pDraw, GCPtr pGC, int narcs, xArc* parcs);
extern void	 miPolyGlyphBlt(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void	 miImageGlyphBlt(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase);
extern void	 miZeroLine(DrawablePtr dst, GCPtr pgc, int mode, int nptInit, DDXPointRec* pptInit);
extern void	 miPaintWindow(WindowPtr pWin, RegionPtr prgn, int what);
extern miDashPtr miDashLine(int npt, DDXPointPtr ppt, unsigned int nDash, unsigned char* pDash, unsigned int offset, int* pnseg);
extern void	 miPushPixels(GCPtr pGC, PixmapPtr pBitMap, DrawablePtr pDrawable, int dx, int dy, int xOrg, int yOrg);
extern RegionPtr miRegionCreate(BoxPtr rect, int size);
extern void	 miRegionInit(RegionPtr pReg, BoxPtr rect, int size);
extern Bool	 miRegionCopy(RegionPtr dst, RegionPtr src);
extern void	 miRegionDestroy(RegionPtr pReg);
extern void	 miRegionUninit(RegionPtr pReg);
extern Bool	 miIntersect(RegionPtr newReg, RegionPtr reg1, RegionPtr reg2);
extern Bool	 miInverse(RegionPtr newReg, RegionPtr reg1, BoxPtr invRect);
extern Bool	 miUnion(RegionPtr newReg, RegionPtr reg1, RegionPtr reg2);
extern Bool	 miSubtract(RegionPtr regD, RegionPtr regM, RegionPtr regS);
extern void	 miRegionReset(RegionPtr pReg, BoxPtr pBox);
extern void	 miTranslateRegion(RegionPtr pReg, int x, int y);
extern int	 miRectIn(RegionPtr region, BoxPtr prect);
extern Bool	 miRegionAppend(RegionPtr dstrgn, RegionPtr rgn);
extern Bool	 miRegionValidate(RegionPtr badreg, Bool* pOverlap);
extern RegionPtr miRectsToRegion(int nrects, xRectangle* prect, int ctype);
extern Bool	 miPointInRegion(RegionPtr pReg, int x, int y, BoxPtr box);
extern Bool	 miRegionNotEmpty(RegionPtr pReg);
extern void	 miRegionEmpty(RegionPtr pReg);
extern BoxPtr	 miRegionExtents(RegionPtr pReg);
extern Bool	 miRectAlloc(RegionPtr pRgn, int n);
#ifdef DEBUG
extern Bool miValidRegion(RegionPtr reg);
#endif
extern void	 miSendExposures(WindowPtr pWin, RegionPtr pRgn, int dx, int dy);
extern void	 miWindowExposures(WindowPtr pWin, RegionPtr prgn, RegionPtr other_exposed);
extern void	 miSendGraphicsExpose(ClientPtr client, RegionPtr pRgn, XID drawable, int major, int minor);
extern RegionPtr miHandleExposures(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty, unsigned long plane);

extern Bool miScreenInit(ScreenPtr pScreen, pointer pbits, int xsize,
			 int ysize, int dpix, int dpiy, int width, int rootDepth,
			 int numDepths, DepthRec* depths, VisualID rootVisual,
			 int numVisuals, VisualRec* visuals, miBSFuncPtr bsfuncs);

extern void miStepDash(int dist, int* pDashIndex, unsigned char* pDash,
		       int numInDashList, int* pDashOffset);
extern void miClearDrawable(DrawablePtr pDraw, GCPtr pGC);
extern int  miClipSpans(RegionPtr prgnDst, DDXPointPtr ppt, int* pwidth,
			int nspans, DDXPointPtr pptNew, int* pwidthNew, int fSorted);
extern int  miFindMaxBand(RegionPtr prgn);
extern void miZeroDashLine(DrawablePtr dst, GCPtr pgc, int mode,
			   int nptInit, DDXPointRec* pptInit);
#endif /* MI_H */
