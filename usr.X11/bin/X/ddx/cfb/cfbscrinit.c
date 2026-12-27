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
/* $XConsortium: cfbscrinit.c,v 5.19 91/06/28 12:40:07 keith Exp $ */

#include "X.h"
#include "Xmd.h"
#include "servermd.h"
#include "scrnintstr.h"
#include "pixmapstr.h"
#include "resource.h"
#include "colormap.h"
#include "colormapst.h"
#include "cfb.h"
#include "mi.h"
#include "mistruct.h"
#include "dix.h"
#include "cfbmskbits.h"
#include "mibstore.h"

extern RegionPtr mfbPixmapToRegion(PixmapPtr pPix);
extern RegionPtr cfbCopyPlane(DrawablePtr pSrcDrawable, DrawablePtr pDstDrawable, GCPtr pGC, int srcx, int srcy, int width, int height, int dstx, int dsty, unsigned long bitPlane);
extern Bool	 mfbAllocatePrivates(ScreenPtr pScreen, int* pWinIndex, int* pGCIndex);

extern int defaultColorVisualClass;

#define _BP 8
#define _RZ ((PSZ + 2) / 3)
#define _RS 0
#define _RM ((1 << _RZ) - 1)
#define _GZ ((PSZ - _RZ + 1) / 2)
#define _GS _RZ
#define _GM (((1 << _GZ) - 1) << _GS)
#define _BZ (PSZ - _RZ - _GZ)
#define _BS (_RZ + _GZ)
#define _BM (((1 << _BZ) - 1) << _BS)
#define _CE (1 << _RZ)

#if PSZ > 8
#if PSZ == 32
unsigned long cfbVisualRedMask	 = 0xff0000;
unsigned long cfbVisualGreenMask = 0x00ff00;
unsigned long cfbVisualBlueMask	 = 0x0000ff;
#else
unsigned long cfbVisualRedMask	 = 0xf800;
unsigned long cfbVisualGreenMask = 0x07e0;
unsigned long cfbVisualBlueMask	 = 0x001f;
#endif

static VisualRec visuals[] = {
    /* vid  class        bpRGB cmpE nplan rMask gMask bMask oRed oGreen oBlue */
    0, TrueColor, 8, 256, CFB_DEPTH, 0, 0, 0, 0, 0, 0};
#else
static VisualRec visuals[] = {
/* vid  class        bpRGB cmpE nplan rMask gMask bMask oRed oGreen oBlue */
#ifndef STATIC_COLOR
    0, PseudoColor, _BP, 1 << PSZ, PSZ, 0, 0, 0, 0, 0, 0,
    0, DirectColor, _BP, _CE, PSZ, _RM, _GM, _BM, _RS, _GS, _BS,
    0, GrayScale, _BP, 1 << PSZ, PSZ, 0, 0, 0, 0, 0, 0,
    0, StaticGray, _BP, 1 << PSZ, PSZ, 0, 0, 0, 0, 0, 0,
#endif
    0, StaticColor, _BP, 1 << PSZ, PSZ, _RM, _GM, _BM, _RS, _GS, _BS,
    0, TrueColor, _BP, _CE, PSZ, _RM, _GM, _BM, _RS, _GS, _BS};
#endif

#define NUMVISUALS ((sizeof visuals) / (sizeof visuals[0]))

static VisualID VIDs[NUMVISUALS];

static DepthRec depths[] = {
    /* depth	numVid		vids */
    1, 0, NULL,
    CFB_DEPTH, NUMVISUALS, VIDs};

#define NUMDEPTHS ((sizeof depths) / (sizeof depths[0]))

int cfbWindowPrivateIndex;
int cfbGCPrivateIndex;

static unsigned long cfbGeneration = 0;

miBSFuncRec cfbBSFuncRec = {
    cfbSaveAreas,
    cfbRestoreAreas,
    NULL,
    NULL,
    NULL,
};

Bool cfbSetupScreen(ScreenPtr pScreen, pointer pbits, int xsize,
		    int ysize, int dpix, int dpiy, int width) {
	int i;

	if(cfbGeneration != serverGeneration) {
		/*  Set up the visual IDs */
		for(i = 0; i < NUMVISUALS; i++) {
			visuals[i].vid = FakeClientID(0);
			VIDs[i]	       = visuals[i].vid;
		}
		cfbGeneration = serverGeneration;
	}
	if(!mfbAllocatePrivates(pScreen,
				&cfbWindowPrivateIndex, &cfbGCPrivateIndex))
		return FALSE;
	if(!AllocateWindowPrivate(pScreen, cfbWindowPrivateIndex,
				  sizeof(cfbPrivWin)) ||
	   !AllocateGCPrivate(pScreen, cfbGCPrivateIndex, sizeof(cfbPrivGC)))
		return FALSE;
	pScreen->defColormap = FakeClientID(0);
	/* let CreateDefColormap do whatever it wants for pixels */
	pScreen->blackPixel = pScreen->whitePixel = (Pixel)0;
	pScreen->QueryBestSize			  = mfbQueryBestSize;
	/* SaveScreen */
	pScreen->GetImage		= cfbGetImage;
	pScreen->GetSpans		= cfbGetSpans;
	pScreen->CreateWindow		= cfbCreateWindow;
	pScreen->DestroyWindow		= cfbDestroyWindow;
	pScreen->PositionWindow		= cfbPositionWindow;
	pScreen->ChangeWindowAttributes = cfbChangeWindowAttributes;
	pScreen->RealizeWindow		= cfbMapWindow;
	pScreen->UnrealizeWindow	= cfbUnmapWindow;
	pScreen->PaintWindowBackground	= cfbPaintWindow;
	pScreen->PaintWindowBorder	= cfbPaintWindow;
	pScreen->CopyWindow		= cfbCopyWindow;
	pScreen->CreatePixmap		= cfbCreatePixmap;
	pScreen->DestroyPixmap		= cfbDestroyPixmap;
	pScreen->RealizeFont		= mfbRealizeFont;
	pScreen->UnrealizeFont		= mfbUnrealizeFont;
	pScreen->CreateGC		= cfbCreateGC;
	pScreen->CreateColormap		= cfbInitializeColormap;
	pScreen->DestroyColormap	= (void (*)(ColormapPtr))NoopDDA;
#ifdef STATIC_COLOR
	pScreen->InstallColormap	= cfbInstallColormap;
	pScreen->UninstallColormap	= cfbUninstallColormap;
	pScreen->ListInstalledColormaps = cfbListInstalledColormaps;
	pScreen->StoreColors		= (void (*)(ColormapPtr, int, xColorItem*))NoopDDA;
#endif
	pScreen->ResolveColor	= cfbResolveColor;
	pScreen->BitmapToRegion = mfbPixmapToRegion;

	mfbRegisterCopyPlaneProc(pScreen, cfbCopyPlane);
	return TRUE;
}

Bool cfbFinishScreenInit(ScreenPtr pScreen, pointer pbits, int xsize,
			 int ysize, int dpix, int dpiy, int width) {
	int i;

	if(defaultColorVisualClass < 0) {
		i = 0;
	} else {
		for(i = 0;
		    (i < NUMVISUALS) && (visuals[i].class != defaultColorVisualClass);
		    i++);
		if(i >= NUMVISUALS)
			i = 0;
	}
#if PSZ > 8
	{
		unsigned long masks[3];
		int	      offsets[3], bits[3], maxbits = 0, j;
		masks[0] = cfbVisualRedMask;
		masks[1] = cfbVisualGreenMask;
		masks[2] = cfbVisualBlueMask;
		for(j = 0; j < 3; j++) {
			offsets[j] = 0;
			while(masks[j] && !(masks[j] & 1)) {
				masks[j] >>= 1;
				offsets[j]++;
			}
			bits[j] = 0;
			while(masks[j] & 1) {
				masks[j] >>= 1;
				bits[j]++;
			}
			if(bits[j] > maxbits) maxbits = bits[j];
		}
		visuals[0].redMask	   = cfbVisualRedMask;
		visuals[0].greenMask	   = cfbVisualGreenMask;
		visuals[0].blueMask	   = cfbVisualBlueMask;
		visuals[0].offsetRed	   = offsets[0];
		visuals[0].offsetGreen	   = offsets[1];
		visuals[0].offsetBlue	   = offsets[2];
		visuals[0].bitsPerRGBValue = maxbits;
		visuals[0].ColormapEntries = 1 << maxbits;
	}
#endif
	return miScreenInit(pScreen, pbits, xsize, ysize, dpix, dpiy, width,
			    CFB_DEPTH, NUMDEPTHS, depths,
			    visuals[i].vid, NUMVISUALS, visuals,
			    &cfbBSFuncRec);
}

/* dts * (inch/dot) * (25.4 mm / inch) = mm */
Bool cfbScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize,
		   int dpix, int dpiy, int width) {
	if(!cfbSetupScreen(pScreen, pbits, xsize, ysize, dpix, dpiy, width))
		return FALSE;
	return cfbFinishScreenInit(pScreen, pbits, xsize, ysize, dpix, dpiy, width);
}
