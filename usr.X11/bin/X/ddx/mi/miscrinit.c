/*

Copyright 1990 by the Massachusetts Institute of Technology

Permission to use, copy, modify, distribute, and sell this software and its
documentation for any purpose is hereby granted without fee, provided that
the above copyright notice appear in all copies and that both that
copyright notice and this permission notice appear in supporting
documentation, and that the name of M.I.T. not be used in advertising or
publicity pertaining to distribution of the software without specific,
written prior permission.  M.I.T. makes no representations about the
suitability of this software for any purpose.  It is provided "as is"
without express or implied warranty.

*/

/* $XConsortium: miscrinit.c,v 5.2 91/05/14 11:17:40 rws Exp $ */

#include "X.h"
#include "servermd.h"
#include "misc.h"
#include "mi.h"
#include "scrnintstr.h"
#include "pixmapstr.h"
#include "mibstore.h"
#include "dix.h"

/*ARGSUSED*/
static Bool
miCloseScreen(int index, ScreenPtr pScreen) {
	xfree(pScreen->devPrivate);
	return TRUE;
}

/*
 * If you pass in bsfuncs, then you must preinitialize the missing
 * screen procs before calling miScreenInit, so that the backing store
 * code can correctly wrap them.
 */

Bool miScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize,
		  int dpix, int dpiy, int width, int rootDepth, int numDepths,
		  DepthRec* depths, VisualID rootVisual, int numVisuals, VisualRec* visuals,
		  miBSFuncPtr bsfuncs) {
	pScreen->width	       = xsize;
	pScreen->height	       = ysize;
	pScreen->mmWidth       = (xsize * 254) / (dpix * 10);
	pScreen->mmHeight      = (ysize * 254) / (dpiy * 10);
	pScreen->numDepths     = numDepths;
	pScreen->rootDepth     = rootDepth;
	pScreen->allowedDepths = depths;
	pScreen->rootVisual    = rootVisual;
	/* defColormap */
	pScreen->minInstalledCmaps   = 1;
	pScreen->maxInstalledCmaps   = 1;
	pScreen->backingStoreSupport = Always;
	pScreen->saveUnderSupport    = NotUseful;
	/* whitePixel, blackPixel */
	if(width) {
		PixmapPtr pPixmap;

		pPixmap = (PixmapPtr)xalloc(sizeof(PixmapRec));
		if(!pPixmap)
			return FALSE;
		pPixmap->drawable.type	       = DRAWABLE_PIXMAP;
		pPixmap->drawable.depth	       = rootDepth;
		pPixmap->drawable.pScreen      = pScreen;
		pPixmap->drawable.serialNumber = 0;
		pPixmap->drawable.x	       = 0;
		pPixmap->drawable.y	       = 0;
		pPixmap->drawable.width	       = xsize;
		pPixmap->drawable.height       = ysize;
		pPixmap->refcnt		       = 1;
		pPixmap->devPrivate.ptr	       = pbits;
		pPixmap->devKind	       = PixmapBytePad(width, rootDepth);
		pScreen->devPrivate	       = (pointer)pPixmap;
#ifdef MITSHM
		ShmRegisterFbFuncs(pScreen);
#endif
	} else
		pScreen->devPrivate = pbits;
	pScreen->numVisuals = numVisuals;
	pScreen->visuals    = visuals;
	if(width)
		pScreen->CloseScreen = miCloseScreen;
	/* else CloseScreen */
	/* QueryBestSize, SaveScreen, GetImage, GetSpans */
	pScreen->PointerNonInterestBox = NULL;
	pScreen->SourceValidate	       = NULL;
	/* CreateWindow, DestroyWindow, PositionWindow, ChangeWindowAttributes */
	/* RealizeWindow, UnrealizeWindow */
	pScreen->ValidateTree	  = miValidateTree;
	pScreen->PostValidateTree = NULL;
	pScreen->WindowExposures  = miWindowExposures;
	/* PaintWindowBackground, PaintWindowBorder, CopyWindow */
	pScreen->ClearToBackground = miClearToBackground;
	pScreen->ClipNotify	   = NULL;
	/* CreatePixmap, DestroyPixmap */
	/* RealizeFont, UnrealizeFont */
	/* CreateGC */
	/* CreateColormap, DestroyColormap, InstallColormap, UninstallColormap */
	/* ListInstalledColormaps, StoreColors, ResolveColor */
	pScreen->RegionCreate	 = miRegionCreate;
	pScreen->RegionInit	 = miRegionInit;
	pScreen->RegionCopy	 = miRegionCopy;
	pScreen->RegionDestroy	 = miRegionDestroy;
	pScreen->RegionUninit	 = miRegionUninit;
	pScreen->Intersect	 = miIntersect;
	pScreen->Union		 = miUnion;
	pScreen->Subtract	 = miSubtract;
	pScreen->Inverse	 = miInverse;
	pScreen->RegionReset	 = miRegionReset;
	pScreen->TranslateRegion = miTranslateRegion;
	pScreen->RectIn		 = miRectIn;
	pScreen->PointInRegion	 = miPointInRegion;
	pScreen->RegionNotEmpty	 = miRegionNotEmpty;
	pScreen->RegionEmpty	 = miRegionEmpty;
	pScreen->RegionExtents	 = miRegionExtents;
	pScreen->RegionAppend	 = miRegionAppend;
	pScreen->RegionValidate	 = miRegionValidate;
	/* BitmapToRegion */
	pScreen->RectsToRegion	    = miRectsToRegion;
	pScreen->SendGraphicsExpose = miSendGraphicsExpose;
	pScreen->BlockHandler	    = (void (*)(int, pointer, pointer, pointer))NoopDDA;
	pScreen->WakeupHandler	    = (void (*)(int, pointer, int, pointer))NoopDDA;
	pScreen->blockData	    = (pointer)0;
	pScreen->wakeupData	    = (pointer)0;
	if(bsfuncs)
		miInitializeBackingStore(pScreen, bsfuncs);
	return TRUE;
}
