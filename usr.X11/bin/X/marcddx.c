#define NEED_EVENTS
#include "X.h"
#include "Xmd.h"
#include "misc.h"
#include "screenint.h"
#include "scrnintstr.h"
#include "input.h"
#include "inputstr.h"
#include "mipointer.h"
#include "servermd.h"
#include "os.h"
#include "colormap.h"
#include "colormapst.h"
#include "resource.h"
#include "windowstr.h"
#include "gcstruct.h"
#include "fontstruct.h"
#include "dixfontstr.h"
#include <X11/keysym.h>
#include <X11/Xproto.h>
#include <sys/fb.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <termios.h>
#include <sys/time.h>
#include <string.h>
#include <errno.h>

extern Bool	     mfbScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize, int dpix, int dpiy, int width);
extern Bool	     mfbCreateDefColormap(ScreenPtr pScreen);
extern Bool	     cfbScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize, int dpix, int dpiy, int width);
extern Bool	     cfbCreateDefColormap(ScreenPtr pScreen);
extern Bool	     cfb16ScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize, int dpix, int dpiy, int width);
extern Bool	     cfb16CreateDefColormap(ScreenPtr pScreen);
extern unsigned long cfb16VisualRedMask;
extern unsigned long cfb16VisualGreenMask;
extern unsigned long cfb16VisualBlueMask;
extern Bool	     cfb32ScreenInit(ScreenPtr pScreen, pointer pbits, int xsize, int ysize, int dpix, int dpiy, int width);
extern Bool	     cfb32CreateDefColormap(ScreenPtr pScreen);
extern unsigned long cfb32VisualRedMask;
extern unsigned long cfb32VisualGreenMask;
extern unsigned long cfb32VisualBlueMask;
extern Bool	     miDCInitialize(ScreenPtr pScreen, miPointerScreenFuncPtr screenFuncs);
extern Bool	     mieqInit(DevicePtr pKbd, DevicePtr pPtr);
extern void	     mieqProcessInputEvents(void);
extern void	     miPointerUpdate(void);
extern int	     AddScreen(Bool (*pfnInit)(int, ScreenPtr, int, char**), int argc, char** argv);
extern Bool	     RegisterBlockAndWakeupHandlers(void (*blockHandler)(pointer, struct timeval**, pointer), void (*wakeupHandler)(pointer, int, pointer), pointer blockData);

#define MARC_WIDTH  800
#define MARC_HEIGHT 600

static int	      marcFbFd = -1;
static struct fb_info marcFb;
static int	      marcDepth	 = 1;
static int	      marcWidth	 = MARC_WIDTH;
static int	      marcHeight = MARC_HEIGHT;
static int	      marcPitch;
static unsigned char* marcBits;
static int	      marcDirect;  /* marcBits is the mapped framebuffer */
static short*	      marcDirtyX1; /* per-row dirty span, x1 >= x2 is clean */
static short*	      marcDirtyX2;
static int	      marcDirtyBytes; /* span area estimate, for flush pacing */
static int	      marcBlitOk = 1; /* FBIOBLIT, cleared on old kernel */
static unsigned char* marcRow;
static unsigned int   marcTable[256];
static ColormapPtr    marcInstalledMap;
static Bool	      marcForceFlush = TRUE;
static long	      marcLastFlush;
static int	      marcForceDepth; /* -depth1/-depth8: 0 = follow fb */
static Bool (*marcPrevCloseScreen)(int, ScreenPtr);
static Bool (*marcPrevCreateGC)(GCPtr);
static void (*marcPrevPaintBackground)(WindowPtr, RegionPtr, int);
static void (*marcPrevPaintBorder)(WindowPtr, RegionPtr, int);
static void (*marcPrevCopyWindow)(WindowPtr, DDXPointRec, RegionPtr);
static void (*marcPrevClearToBackground)(WindowPtr, short, short, unsigned short, unsigned short, Bool);
static RegionPtr (*marcPrevRestoreAreas)(WindowPtr, RegionPtr);
static void (*marcPrevExposeCopy)(WindowPtr, DrawablePtr, GCPtr, RegionPtr, int, int, int, int, unsigned long);
static Bool (*marcPrevDisplayCursor)(ScreenPtr, CursorPtr);
static Bool (*marcPrevSetCursorPosition)(ScreenPtr, int, int, Bool);
static int	 marcCursorX, marcCursorY; /* last SetCursorPosition */
static Bool	 marcCloseScreen(int, ScreenPtr);
static DevicePtr marcPointer, marcKeyboard;
static int	 marcEscState;
static long	 marcEscTime;
static void	 marcEscTimeout(pointer pTimeout);
static void	 marcReadKeyboard(void);
static void	 marcReadMouse(void);

static unsigned int
marcPack(int r, int g, int b) {
	if(marcFb.red_mask_size == 0) return 0;
	return ((unsigned int)(r >> (8 - marcFb.red_mask_size)) << marcFb.red_mask_pos) |
	       ((unsigned int)(g >> (8 - marcFb.green_mask_size)) << marcFb.green_mask_pos) |
	       ((unsigned int)(b >> (8 - marcFb.blue_mask_size)) << marcFb.blue_mask_pos);
}

/* rebuild conversion table (or hardware palette) from installed map */
static void
marcUpdateColormap(void) {
	ColormapPtr pmap = marcInstalledMap;
	int	    i;

	if(marcDepth == 1) {
		marcTable[0] = marcPack(255, 255, 255);
		marcTable[1] = marcPack(0, 0, 0);
		if(marcFbFd >= 0 && marcFb.bpp >= 2 && marcFb.bpp <= 8) {
			struct fb_palette pal;
			pal.index = 0;
			pal.r = pal.g = pal.b = 255;
			ioctl(marcFbFd, FBIOSETPALETTE, &pal);
			pal.index = 1;
			pal.r = pal.g = pal.b = 0;
			ioctl(marcFbFd, FBIOSETPALETTE, &pal);
		}
		marcForceFlush = TRUE;
		return;
	}
	if(marcDepth > 8) return;
	for(i = 0; i < 256; i++) {
		int r = i, g = i, b = i;
		if(pmap) {
			VisualPtr pVisual = pmap->pVisual;
			if((pVisual->class | DynamicClass) == DirectColor) {
				r = pmap->red[(i & pVisual->redMask) >> pVisual->offsetRed].co.local.red >> 8;
				g = pmap->green[(i & pVisual->greenMask) >> pVisual->offsetGreen].co.local.green >> 8;
				b = pmap->blue[(i & pVisual->blueMask) >> pVisual->offsetBlue].co.local.blue >> 8;
			} else if(i < pVisual->ColormapEntries) {
				Entry* pent = &pmap->red[i];
				if(pent->fShared) {
					r = pent->co.shco.red->color >> 8;
					g = pent->co.shco.green->color >> 8;
					b = pent->co.shco.blue->color >> 8;
				} else {
					r = pent->co.local.red >> 8;
					g = pent->co.local.green >> 8;
					b = pent->co.local.blue >> 8;
				}
			}
		}
		marcTable[i] = marcPack(r, g, b);
		if(marcFbFd >= 0 && marcFb.bpp <= 8) {
			struct fb_palette pal;
			pal.index = i;
			pal.r	  = r;
			pal.g	  = g;
			pal.b	  = b;
			ioctl(marcFbFd, FBIOSETPALETTE, &pal);
		}
	}
	marcForceFlush = TRUE;
}

static void
marcInstallColormap(ColormapPtr pmap) {
	if(pmap == marcInstalledMap) return;
	if(marcInstalledMap)
		WalkTree(marcInstalledMap->pScreen, TellLostMap,
			 (pointer)&marcInstalledMap->mid);
	marcInstalledMap = pmap;
	marcUpdateColormap();
	WalkTree(pmap->pScreen, TellGainedMap, (pointer)&pmap->mid);
}

static void
marcUninstallColormap(ColormapPtr pmap) {
	if(pmap == marcInstalledMap && pmap->mid != pmap->pScreen->defColormap) {
		ColormapPtr defMap = (ColormapPtr)LookupIDByType(
		    pmap->pScreen->defColormap, RT_COLORMAP);
		if(defMap) marcInstallColormap(defMap);
	}
}

static int
marcListInstalledColormaps(ScreenPtr pScreen, Colormap* pmaps) {
	(void)pScreen;
	if(!marcInstalledMap) return 0;
	*pmaps = marcInstalledMap->mid;
	return 1;
}

static void
marcStoreColors(ColormapPtr pmap, int ndef, xColorItem* pdef) {
	(void)ndef;
	(void)pdef;
	if(pmap == marcInstalledMap) marcUpdateColormap();
}

static int
marcBit(unsigned char* line, int x) {
#if BITMAP_BIT_ORDER == MSBFirst
	return (line[x / 8] >> (7 - x % 8)) & 1;
#else
	return (line[x / 8] >> (x % 8)) & 1;
#endif
}

/* convert one shadow scanline into marcRow; returns fb bytes */
static int
marcConvertRow(unsigned char* line) {
	int x;

	if(marcDepth == 16) {
		memcpy(marcRow, line, marcWidth * 2);
		return marcWidth * 2;
	}
	if(marcDepth == 24) {
		if(marcFb.bpp == 32) {
			memcpy(marcRow, line, marcWidth * 4);
			return marcWidth * 4;
		}
		for(x = 0; x < marcWidth; x++)
			memcpy(marcRow + x * 3, line + x * 4, 3);
		return marcWidth * 3;
	}
	if(marcDepth == 8) {
		if(marcFb.bpp == 8) {
			memcpy(marcRow, line, marcWidth);
			return marcWidth;
		}
		if(marcFb.bpp == 16) {
			unsigned short* out = (unsigned short*)marcRow;
			for(x = 0; x < marcWidth; x++) out[x] = (unsigned short)marcTable[line[x]];
			return marcWidth * 2;
		}
		if(marcFb.bpp == 24) {
			for(x = 0; x < marcWidth; x++) {
				unsigned int v = marcTable[line[x]];
				memcpy(marcRow + x * 3, &v, 3);
			}
			return marcWidth * 3;
		}
		if(marcFb.bpp == 32) {
			unsigned int* out = (unsigned int*)marcRow;
			for(x = 0; x < marcWidth; x++) out[x] = marcTable[line[x]];
			return marcWidth * 4;
		}
		/* palette 1/2/4bpp: pack indices MSB first */
		{
			int ppb	 = 8 / marcFb.bpp;
			int mask = (1 << marcFb.bpp) - 1;
			int n	 = (marcWidth + ppb - 1) / ppb;
			memset(marcRow, 0, n);
			for(x = 0; x < marcWidth; x++)
				marcRow[x / ppb] |= (line[x] & mask) << (8 - marcFb.bpp * (x % ppb + 1));
			return n;
		}
	}
	if(marcFb.bpp == 1) {
		int n = (marcWidth + 7) / 8;
#if BITMAP_BIT_ORDER == MSBFirst
		memcpy(marcRow, line, n);
#else
		memset(marcRow, 0, n);
		for(x = 0; x < marcWidth; x++)
			marcRow[x / 8] |= marcBit(line, x) << (7 - x % 8);
#endif
		return n;
	}
	if(marcFb.bpp == 2 || marcFb.bpp == 4) {
		int ppb = 8 / marcFb.bpp;
		int n	= (marcWidth + ppb - 1) / ppb;
		memset(marcRow, 0, n);
		for(x = 0; x < marcWidth; x++) {
			int bit = marcBit(line, x);
			marcRow[x / ppb] |= bit << (8 - marcFb.bpp * (x % ppb + 1));
		}
		return n;
	}
	for(x = 0; x < marcWidth; x++) {
		int bit = marcBit(line, x);
		if(marcFb.bpp == 8) marcRow[x] = bit;
		else if(marcFb.bpp == 16)
			((unsigned short*)marcRow)[x] = (unsigned short)marcTable[bit];
		else if(marcFb.bpp == 32)
			((unsigned int*)marcRow)[x] = marcTable[bit];
		else if(marcFb.bpp == 24) {
			unsigned int v = marcTable[bit];
			memcpy(marcRow + x * 3, &v, 3);
		}
	}
	return marcWidth * (marcFb.bpp / 8);
}

static void
marcMarkRect(int x, int y, int w, int h) {
	int y2, x2, i;

	if(marcDirect || !marcDirtyX1) return;
	if(w <= 0 || h <= 0) return;
	x2 = x + w;
	y2 = y + h;
	if(x < 0) x = 0;
	if(y < 0) y = 0;
	if(x2 > marcWidth) x2 = marcWidth;
	if(y2 > marcHeight) y2 = marcHeight;
	for(i = y; i < y2; i++) {
		int old = marcDirtyX2[i] - marcDirtyX1[i];
		if(old < 0) old = 0;
		if(x < marcDirtyX1[i]) marcDirtyX1[i] = x;
		if(x2 > marcDirtyX2[i]) marcDirtyX2[i] = x2;
		marcDirtyBytes += (marcDirtyX2[i] - marcDirtyX1[i]) - old;
	}
}

static void
marcMarkAll(void) {
	int i;

	if(!marcDirtyX1) return;
	for(i = 0; i < marcHeight; i++) {
		marcDirtyX1[i] = 0;
		marcDirtyX2[i] = marcWidth;
	}
	marcDirtyBytes = marcWidth * marcHeight;
}

static void
marcMarkDrawable(DrawablePtr pDrawable, int x, int y, int w, int h) {
	BoxPtr ext;

	if(pDrawable->type != DRAWABLE_WINDOW) return;
	ext = &((WindowPtr)pDrawable)->borderClip.extents;
	x += pDrawable->x;
	y += pDrawable->y;
	if(x < ext->x1) {
		w -= ext->x1 - x;
		x = ext->x1;
	}
	if(y < ext->y1) {
		h -= ext->y1 - y;
		y = ext->y1;
	}
	if(x + w > ext->x2) w = ext->x2 - x;
	if(y + h > ext->y2) h = ext->y2 - y;
	marcMarkRect(x, y, w, h);
}

static void
marcMarkRegion(RegionPtr pRegion) {
	if(!pRegion) return;
	marcMarkRect(pRegion->extents.x1, pRegion->extents.y1,
		     pRegion->extents.x2 - pRegion->extents.x1,
		     pRegion->extents.y2 - pRegion->extents.y1);
}

static void
marcMarkWindow(WindowPtr pWin) {
	marcMarkRegion(&pWin->borderClip);
}

static void
marcFlush(void) {
	int y;
	int identity = marcDepth == 8 && marcFb.bpp == 8 && marcPitch == marcFb.pitch;

	if(marcDirect) return;
	if(marcFbFd < 0 || !marcBits || !marcDirtyX1) return;
	marcLastFlush = GetTimeInMillis();
	if(marcForceFlush) {
		marcMarkAll();
		marcForceFlush = FALSE;
	}
	for(y = 0; y < marcHeight; y++) {
		int x1 = marcDirtyX1[y];
		int x2 = marcDirtyX2[y];
		int n;

		if(x1 >= x2) continue;
		if(identity) {
			int y0 = y;
			while(y + 1 < marcHeight &&
			      marcDirtyX1[y + 1] == x1 && marcDirtyX2[y + 1] == x2)
				y++;
			if(marcBlitOk) {
				struct fb_blit blit;
				blit.off      = y0 * marcFb.pitch + x1;
				blit.width    = x2 - x1;
				blit.height   = y - y0 + 1;
				blit.dstpitch = marcFb.pitch;
				blit.srcpitch = marcPitch;
				blit.pixels   = marcBits + y0 * marcPitch + x1;
				if(ioctl(marcFbFd, FBIOBLIT, &blit) == 0) {
					int i;
					for(i = y0; i <= y; i++) {
						marcDirtyX1[i] = marcWidth;
						marcDirtyX2[i] = 0;
					}
					continue;
				}
				marcBlitOk = 0; /* this is for old kernel, we do not really need this */
			}
			for(; y0 <= y; y0++) {
				n = x2 - x1;
				if(lseek(marcFbFd, (off_t)y0 * marcFb.pitch + x1, SEEK_SET) < 0) return;
				if(write(marcFbFd, marcBits + y0 * marcPitch + x1, n) != n) return;
				marcDirtyX1[y0] = marcWidth;
				marcDirtyX2[y0] = 0;
			}
			continue;
		}
		n = marcConvertRow(marcBits + y * marcPitch);
		if(lseek(marcFbFd, (off_t)y * marcFb.pitch, SEEK_SET) < 0) return;
		if(write(marcFbFd, marcRow, n) != n) return;
		marcDirtyX1[y] = marcWidth;
		marcDirtyX2[y] = 0;
	}
	marcDirtyBytes = 0;
}

static void
marcBlockHandler(pointer blockData, struct timeval** pTimeout, pointer pReadmask) {
	int interval;
	(void)blockData;
	(void)pReadmask;
	marcEscTimeout((pointer)pTimeout);
	if(marcDirect || !marcDirtyX1 || marcDirtyBytes == 0) {
		if(marcForceFlush) marcFlush();
		return;
	}
	interval = marcDirtyBytes > 196608 ? 50 : marcDirtyBytes > 49152 ? 33
									 : 16;
	if(!marcForceFlush && GetTimeInMillis() - marcLastFlush < interval) {
		static struct timeval tv;
		tv.tv_sec  = 0;
		tv.tv_usec = interval * 1000;
		if(!*pTimeout || (*pTimeout)->tv_sec > 0 ||
		   (*pTimeout)->tv_usec > interval * 1000)
			*pTimeout = &tv;
		return;
	}
	marcFlush();
}

typedef struct {
	GCFuncs* wrapFuncs;
	GCOps*	 wrapOps;
} marcGCRec;

static int	     marcGCIndex = -1;
static unsigned long marcGCGeneration;
static GCFuncs	     marcGCFuncs;
static GCOps	     marcGCOps;

#define MARC_GC_PRIV(pGC) ((marcGCRec*)(pGC)->devPrivates[marcGCIndex].ptr)

static void
marcGCUnwrap(GCPtr pGC) {
	marcGCRec* priv = MARC_GC_PRIV(pGC);
	pGC->funcs	= priv->wrapFuncs;
	pGC->ops	= priv->wrapOps;
}

static GCOps*
marcGCFuncPrologue(GCPtr pGC) {
	GCOps* outer = pGC->ops;
	marcGCUnwrap(pGC);
	return outer;
}

static void
marcGCFuncEpilogue(GCPtr pGC, GCOps* outer) {
	marcGCRec* priv = MARC_GC_PRIV(pGC);
	if(pGC->ops != priv->wrapOps) priv->wrapOps = pGC->ops;
	priv->wrapFuncs = pGC->funcs;
	pGC->funcs	= &marcGCFuncs;
	pGC->ops	= outer;
}

static void
marcGCWrap(GCPtr pGC) {
	marcGCRec* priv = MARC_GC_PRIV(pGC);
	priv->wrapFuncs = pGC->funcs;
	pGC->funcs	= &marcGCFuncs;
	if(priv->wrapOps) {
		priv->wrapOps = pGC->ops;
		pGC->ops      = &marcGCOps;
	}
}

static void
marcValidateGC(GCPtr pGC, Mask changes, DrawablePtr pDrawable) {
	GCOps* outer = marcGCFuncPrologue(pGC);
	(*pGC->funcs->ValidateGC)(pGC, changes, pDrawable);
	marcGCFuncEpilogue(pGC, outer);
}

static void
marcChangeGC(GCPtr pGC, BITS32 mask) {
	GCOps* outer = marcGCFuncPrologue(pGC);
	(*pGC->funcs->ChangeGC)(pGC, mask);
	marcGCFuncEpilogue(pGC, outer);
}

static void
marcCopyGC(GCPtr pGCSrc, unsigned long mask, GCPtr pGCDst) {
	GCOps* outer = marcGCFuncPrologue(pGCDst);
	(*pGCDst->funcs->CopyGC)(pGCSrc, mask, pGCDst);
	marcGCFuncEpilogue(pGCDst, outer);
}

static void
marcDestroyGC(GCPtr pGC) {
	GCOps* outer = marcGCFuncPrologue(pGC);
	(*pGC->funcs->DestroyGC)(pGC);
	marcGCFuncEpilogue(pGC, outer);
}

static void
marcChangeClip(GCPtr pGC, int type, pointer pvalue, int nrects) {
	GCOps* outer = marcGCFuncPrologue(pGC);
	(*pGC->funcs->ChangeClip)(pGC, type, pvalue, nrects);
	marcGCFuncEpilogue(pGC, outer);
}

static void
marcDestroyClip(GCPtr pGC) {
	GCOps* outer = marcGCFuncPrologue(pGC);
	(*pGC->funcs->DestroyClip)(pGC);
	marcGCFuncEpilogue(pGC, outer);
}

static void
marcCopyClip(GCPtr pGCDst, GCPtr pGCSrc) {
	GCOps* outer = marcGCFuncPrologue(pGCDst);
	(*pGCDst->funcs->CopyClip)(pGCDst, pGCSrc);
	marcGCFuncEpilogue(pGCDst, outer);
}

#define MARC_OP_CALL(pGC, op, args) \
	do { \
		marcGCUnwrap(pGC); \
		(*pGC->ops->op) args; \
		marcGCWrap(pGC); \
	} while(0)

static void
marcFillSpans(DrawablePtr pDrawable, GCPtr pGC, int nInit, DDXPointPtr pptInit, int* pwidthInit, int fSorted) {
	int i;
	if(pDrawable->type == DRAWABLE_WINDOW)
		for(i = 0; i < nInit; i++)
			marcMarkRect(pptInit[i].x, pptInit[i].y, pwidthInit[i], 1);
	MARC_OP_CALL(pGC, FillSpans, (pDrawable, pGC, nInit, pptInit, pwidthInit, fSorted));
}

static void
marcSetSpans(DrawablePtr pDrawable, GCPtr pGC, unsigned int* psrc, DDXPointPtr ppt, int* pwidth, int nspans, int fSorted) {
	int i;
	if(pDrawable->type == DRAWABLE_WINDOW)
		for(i = 0; i < nspans; i++)
			marcMarkRect(ppt[i].x, ppt[i].y, pwidth[i], 1);
	MARC_OP_CALL(pGC, SetSpans, (pDrawable, pGC, psrc, ppt, pwidth, nspans, fSorted));
}

static void
marcPutImage(DrawablePtr pDrawable, GCPtr pGC, int depth, int x, int y, int w, int h, int leftPad, unsigned int format, char* pBits) {
	marcMarkDrawable(pDrawable, x, y, w, h);
	MARC_OP_CALL(pGC, PutImage, (pDrawable, pGC, depth, x, y, w, h, leftPad, format, pBits));
}

static RegionPtr
marcCopyArea(DrawablePtr pSrc, DrawablePtr pDst, GCPtr pGC, int srcx, int srcy, int w, int h, int dstx, int dsty) {
	RegionPtr ret;
	marcMarkDrawable(pDst, dstx, dsty, w, h);
	marcGCUnwrap(pGC);
	ret = (*pGC->ops->CopyArea)(pSrc, pDst, pGC, srcx, srcy, w, h, dstx, dsty);
	marcGCWrap(pGC);
	return ret;
}

static RegionPtr
marcCopyPlane(DrawablePtr pSrc, DrawablePtr pDst, GCPtr pGC, int srcx, int srcy, int w, int h, int dstx, int dsty, unsigned long plane) {
	RegionPtr ret;
	marcMarkDrawable(pDst, dstx, dsty, w, h);
	marcGCUnwrap(pGC);
	ret = (*pGC->ops->CopyPlane)(pSrc, pDst, pGC, srcx, srcy, w, h, dstx, dsty, plane);
	marcGCWrap(pGC);
	return ret;
}

static void
marcMarkPoints(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr ppt, int pad) {
	int i, x, y, x1, y1, x2, y2;
	if(npt <= 0) return;
	x = x1 = x2 = ppt[0].x;
	y = y1 = y2 = ppt[0].y;
	for(i = 1; i < npt; i++) {
		if(mode == CoordModePrevious) {
			x += ppt[i].x;
			y += ppt[i].y;
		} else {
			x = ppt[i].x;
			y = ppt[i].y;
		}
		if(x < x1) x1 = x;
		if(y < y1) y1 = y;
		if(x > x2) x2 = x;
		if(y > y2) y2 = y;
	}
	marcMarkDrawable(pDrawable, x1 - pad, y1 - pad,
			 x2 - x1 + 2 * pad + 1, y2 - y1 + 2 * pad + 1);
}

static void
marcPolyPoint(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, xPoint* pptInit) {
	int i, x, y;
	x = y = 0;
	for(i = 0; i < npt; i++) {
		if(mode == CoordModePrevious) {
			x += pptInit[i].x;
			y += pptInit[i].y;
		} else {
			x = pptInit[i].x;
			y = pptInit[i].y;
		}
		marcMarkDrawable(pDrawable, x, y, 1, 1);
	}
	MARC_OP_CALL(pGC, PolyPoint, (pDrawable, pGC, mode, npt, pptInit));
}

static void
marcPolylines(DrawablePtr pDrawable, GCPtr pGC, int mode, int npt, DDXPointPtr pptInit) {
	marcMarkPoints(pDrawable, pGC, mode, npt, pptInit,
		       pGC->lineWidth / 2 + 1);
	MARC_OP_CALL(pGC, Polylines, (pDrawable, pGC, mode, npt, pptInit));
}

static void
marcPolySegment(DrawablePtr pDrawable, GCPtr pGC, int nseg, xSegment* pSegs) {
	int i, pad = pGC->lineWidth / 2 + 1;
	for(i = 0; i < nseg; i++) {
		int x1 = pSegs[i].x1 < pSegs[i].x2 ? pSegs[i].x1 : pSegs[i].x2;
		int y1 = pSegs[i].y1 < pSegs[i].y2 ? pSegs[i].y1 : pSegs[i].y2;
		int x2 = pSegs[i].x1 > pSegs[i].x2 ? pSegs[i].x1 : pSegs[i].x2;
		int y2 = pSegs[i].y1 > pSegs[i].y2 ? pSegs[i].y1 : pSegs[i].y2;
		marcMarkDrawable(pDrawable, x1 - pad, y1 - pad,
				 x2 - x1 + 2 * pad + 1, y2 - y1 + 2 * pad + 1);
	}
	MARC_OP_CALL(pGC, PolySegment, (pDrawable, pGC, nseg, pSegs));
}

static void
marcPolyRectangle(DrawablePtr pDrawable, GCPtr pGC, int nrects, xRectangle* pRects) {
	int i, pad = pGC->lineWidth / 2 + 1;
	for(i = 0; i < nrects; i++)
		marcMarkDrawable(pDrawable, pRects[i].x - pad, pRects[i].y - pad,
				 pRects[i].width + 2 * pad + 1,
				 pRects[i].height + 2 * pad + 1);
	MARC_OP_CALL(pGC, PolyRectangle, (pDrawable, pGC, nrects, pRects));
}

static void
marcPolyArc(DrawablePtr pDrawable, GCPtr pGC, int narcs, xArc* parcs) {
	int i, pad = pGC->lineWidth / 2 + 1;
	for(i = 0; i < narcs; i++)
		marcMarkDrawable(pDrawable, parcs[i].x - pad, parcs[i].y - pad,
				 parcs[i].width + 2 * pad + 1,
				 parcs[i].height + 2 * pad + 1);
	MARC_OP_CALL(pGC, PolyArc, (pDrawable, pGC, narcs, parcs));
}

static void
marcFillPolygon(DrawablePtr pDrawable, GCPtr pGC, int shape, int mode, int count, DDXPointPtr pPts) {
	marcMarkPoints(pDrawable, pGC, mode, count, pPts, 1);
	MARC_OP_CALL(pGC, FillPolygon, (pDrawable, pGC, shape, mode, count, pPts));
}

static void
marcPolyFillRect(DrawablePtr pDrawable, GCPtr pGC, int nrectFill, xRectangle* prectInit) {
	int i;
	for(i = 0; i < nrectFill; i++)
		marcMarkDrawable(pDrawable, prectInit[i].x, prectInit[i].y,
				 prectInit[i].width, prectInit[i].height);
	MARC_OP_CALL(pGC, PolyFillRect, (pDrawable, pGC, nrectFill, prectInit));
}

static void
marcPolyFillArc(DrawablePtr pDrawable, GCPtr pGC, int narcs, xArc* parcs) {
	int i;
	for(i = 0; i < narcs; i++)
		marcMarkDrawable(pDrawable, parcs[i].x, parcs[i].y,
				 parcs[i].width + 1, parcs[i].height + 1);
	MARC_OP_CALL(pGC, PolyFillArc, (pDrawable, pGC, narcs, parcs));
}

static void
marcMarkText(DrawablePtr pDrawable, GCPtr pGC, int x, int y, int count) {
	int ascent = 16, descent = 4, width = count * 16;
	if(pGC->font) {
		ascent	= FONTASCENT(pGC->font);
		descent = FONTDESCENT(pGC->font);
		width	= FONTMAXBOUNDS(pGC->font, characterWidth) * count;
		if(width < 0) width = -width;
	}
	marcMarkDrawable(pDrawable, x - 8, y - ascent,
			 width + 16, ascent + descent);
}

static int
marcPolyText8(DrawablePtr pDrawable, GCPtr pGC, int x, int y, int count, char* chars) {
	int ret;
	marcMarkText(pDrawable, pGC, x, y, count);
	marcGCUnwrap(pGC);
	ret = (*pGC->ops->PolyText8)(pDrawable, pGC, x, y, count, chars);
	marcGCWrap(pGC);
	return ret;
}

static int
marcPolyText16(DrawablePtr pDrawable, GCPtr pGC, int x, int y, int count, unsigned short* chars) {
	int ret;
	marcMarkText(pDrawable, pGC, x, y, count);
	marcGCUnwrap(pGC);
	ret = (*pGC->ops->PolyText16)(pDrawable, pGC, x, y, count, chars);
	marcGCWrap(pGC);
	return ret;
}

static void
marcImageText8(DrawablePtr pDrawable, GCPtr pGC, int x, int y, int count, char* chars) {
	marcMarkText(pDrawable, pGC, x, y, count);
	MARC_OP_CALL(pGC, ImageText8, (pDrawable, pGC, x, y, count, chars));
}

static void
marcImageText16(DrawablePtr pDrawable, GCPtr pGC, int x, int y, int count, unsigned short* chars) {
	marcMarkText(pDrawable, pGC, x, y, count);
	MARC_OP_CALL(pGC, ImageText16, (pDrawable, pGC, x, y, count, chars));
}

static void
marcMarkGlyphs(DrawablePtr pDrawable, int x, int y, unsigned int nglyph, CharInfoPtr* ppci) {
	unsigned int i;
	int	     width = 0, ascent = 0, descent = 0;
	for(i = 0; i < nglyph; i++) {
		if(!ppci[i]) continue;
		width += ppci[i]->metrics.characterWidth;
		if(ppci[i]->metrics.ascent > ascent)
			ascent = ppci[i]->metrics.ascent;
		if(ppci[i]->metrics.descent > descent)
			descent = ppci[i]->metrics.descent;
	}
	if(width < 0) width = -width;
	marcMarkDrawable(pDrawable, x - 8, y - ascent,
			 width + 16, ascent + descent);
}

static void
marcImageGlyphBlt(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase) {
	marcMarkGlyphs(pDrawable, x, y, nglyph, ppci);
	MARC_OP_CALL(pGC, ImageGlyphBlt, (pDrawable, pGC, x, y, nglyph, ppci, pglyphBase));
}

static void
marcPolyGlyphBlt(DrawablePtr pDrawable, GCPtr pGC, int x, int y, unsigned int nglyph, CharInfoPtr* ppci, unsigned char* pglyphBase) {
	marcMarkGlyphs(pDrawable, x, y, nglyph, ppci);
	MARC_OP_CALL(pGC, PolyGlyphBlt, (pDrawable, pGC, x, y, nglyph, ppci, pglyphBase));
}

static void
marcPushPixels(GCPtr pGC, PixmapPtr pBitMap, DrawablePtr pDrawable, int w, int h, int x, int y) {
	marcMarkDrawable(pDrawable, x, y, w, h);
	MARC_OP_CALL(pGC, PushPixels, (pGC, pBitMap, pDrawable, w, h, x, y));
}

static void
marcLineHelper(void) {
}

static Bool
marcCreateGC(GCPtr pGC) {
	marcGCRec* priv;
	Bool	   ret	       = (*marcPrevCreateGC)(pGC);
	pGC->pScreen->CreateGC = marcCreateGC;
	if(!ret) return FALSE;
	priv		= MARC_GC_PRIV(pGC);
	priv->wrapFuncs = pGC->funcs;
	priv->wrapOps	= pGC->ops;
	pGC->funcs	= &marcGCFuncs;
	pGC->ops	= &marcGCOps;
	return TRUE;
}

static void
marcPaintBackground(WindowPtr pWin, RegionPtr pRegion, int what) {
	marcMarkRegion(pRegion);
	(*marcPrevPaintBackground)(pWin, pRegion, what);
	pWin->drawable.pScreen->PaintWindowBackground = marcPaintBackground;
}

static void
marcPaintBorder(WindowPtr pWin, RegionPtr pRegion, int what) {
	marcMarkRegion(pRegion);
	(*marcPrevPaintBorder)(pWin, pRegion, what);
	pWin->drawable.pScreen->PaintWindowBorder = marcPaintBorder;
}

static void
marcCopyWindow(WindowPtr pWin, DDXPointRec ptOldOrg, RegionPtr pRegion) {
	marcMarkWindow(pWin);
	marcMarkRegion(pRegion);
	(*marcPrevCopyWindow)(pWin, ptOldOrg, pRegion);
	pWin->drawable.pScreen->CopyWindow = marcCopyWindow;
}

static void
marcClearToBackground(WindowPtr pWin, short x, short y, unsigned short w, unsigned short h, Bool generateExposures) {
	if(w == 0 || h == 0) marcMarkWindow(pWin);
	else
		marcMarkDrawable((DrawablePtr)pWin, x, y, w, h);
	(*marcPrevClearToBackground)(pWin, x, y, w, h, generateExposures);
	pWin->drawable.pScreen->ClearToBackground = marcClearToBackground;
}

static RegionPtr
marcRestoreAreas(WindowPtr pWin, RegionPtr prgnExposed) {
	RegionPtr ret;
	marcMarkRegion(prgnExposed);
	ret				     = (*marcPrevRestoreAreas)(pWin, prgnExposed);
	pWin->drawable.pScreen->RestoreAreas = marcRestoreAreas;
	return ret;
}

static void
marcExposeCopy(WindowPtr pWin, DrawablePtr pDst, GCPtr pGC, RegionPtr pRegion, int srcx, int srcy, int dstx, int dsty, unsigned long plane) {
	marcMarkRegion(pRegion);
	(*marcPrevExposeCopy)(pWin, pDst, pGC, pRegion, srcx, srcy, dstx, dsty, plane);
	pWin->drawable.pScreen->ExposeCopy = marcExposeCopy;
}

static void
marcMarkCursor(void) {
	marcMarkRect(marcCursorX - 64, marcCursorY - 64, 128, 128);
}

static Bool
marcDisplayCursor(ScreenPtr pScreen, CursorPtr pCursor) {
	Bool ret;
	marcMarkCursor();
	ret		       = (*marcPrevDisplayCursor)(pScreen, pCursor);
	pScreen->DisplayCursor = marcDisplayCursor;
	marcMarkCursor();
	return ret;
}

static Bool
marcSetCursorPosition(ScreenPtr pScreen, int x, int y, Bool generateEvent) {
	Bool ret;
	marcMarkCursor();
	ret			   = (*marcPrevSetCursorPosition)(pScreen, x, y, generateEvent);
	pScreen->SetCursorPosition = marcSetCursorPosition;
	marcCursorX		   = x;
	marcCursorY		   = y;
	marcMarkCursor();
	return ret;
}

static Bool
marcWrapScreen(ScreenPtr pScreen) {
	if(marcDirect || marcFbFd < 0) return TRUE;
	if(marcGCGeneration != serverGeneration) {
		marcGCIndex = AllocateGCPrivateIndex();
		if(marcGCIndex < 0) return FALSE;
		marcGCGeneration	= serverGeneration;
		marcGCFuncs.ValidateGC	= marcValidateGC;
		marcGCFuncs.ChangeGC	= marcChangeGC;
		marcGCFuncs.CopyGC	= marcCopyGC;
		marcGCFuncs.DestroyGC	= marcDestroyGC;
		marcGCFuncs.ChangeClip	= marcChangeClip;
		marcGCFuncs.DestroyClip = marcDestroyClip;
		marcGCFuncs.CopyClip	= marcCopyClip;
		marcGCOps.FillSpans	= marcFillSpans;
		marcGCOps.SetSpans	= marcSetSpans;
		marcGCOps.PutImage	= marcPutImage;
		marcGCOps.CopyArea	= marcCopyArea;
		marcGCOps.CopyPlane	= marcCopyPlane;
		marcGCOps.PolyPoint	= marcPolyPoint;
		marcGCOps.Polylines	= marcPolylines;
		marcGCOps.PolySegment	= marcPolySegment;
		marcGCOps.PolyRectangle = marcPolyRectangle;
		marcGCOps.PolyArc	= marcPolyArc;
		marcGCOps.FillPolygon	= marcFillPolygon;
		marcGCOps.PolyFillRect	= marcPolyFillRect;
		marcGCOps.PolyFillArc	= marcPolyFillArc;
		marcGCOps.PolyText8	= marcPolyText8;
		marcGCOps.PolyText16	= marcPolyText16;
		marcGCOps.ImageText8	= marcImageText8;
		marcGCOps.ImageText16	= marcImageText16;
		marcGCOps.ImageGlyphBlt = marcImageGlyphBlt;
		marcGCOps.PolyGlyphBlt	= marcPolyGlyphBlt;
		marcGCOps.PushPixels	= marcPushPixels;
		marcGCOps.LineHelper	= marcLineHelper;
	}
	if(!AllocateGCPrivate(pScreen, marcGCIndex, sizeof(marcGCRec)))
		return FALSE;
	marcPrevCreateGC	       = pScreen->CreateGC;
	marcPrevPaintBackground	       = pScreen->PaintWindowBackground;
	marcPrevPaintBorder	       = pScreen->PaintWindowBorder;
	marcPrevCopyWindow	       = pScreen->CopyWindow;
	marcPrevClearToBackground      = pScreen->ClearToBackground;
	marcPrevRestoreAreas	       = pScreen->RestoreAreas;
	marcPrevExposeCopy	       = pScreen->ExposeCopy;
	marcPrevDisplayCursor	       = pScreen->DisplayCursor;
	marcPrevSetCursorPosition      = pScreen->SetCursorPosition;
	pScreen->CreateGC	       = marcCreateGC;
	pScreen->PaintWindowBackground = marcPaintBackground;
	pScreen->PaintWindowBorder     = marcPaintBorder;
	pScreen->CopyWindow	       = marcCopyWindow;
	pScreen->ClearToBackground     = marcClearToBackground;
	pScreen->RestoreAreas	       = marcRestoreAreas;
	pScreen->ExposeCopy	       = marcExposeCopy;
	pScreen->DisplayCursor	       = marcDisplayCursor;
	pScreen->SetCursorPosition     = marcSetCursorPosition;
	return TRUE;
}

static void
marcWakeupHandler(pointer blockData, int result, pointer pReadmask) {
	(void)blockData;
	(void)result;
	(void)pReadmask;
	/* dispatch only calls ProcessInputEvents once mieq is non-empty,
	   so input must be read and enqueued here, after select */
	marcReadKeyboard();
	marcReadMouse();
}

static Bool
marcCloseScreen(int i, ScreenPtr pScreen) {
	marcFlush();
	if(marcPrevCreateGC) {
		pScreen->CreateGC	       = marcPrevCreateGC;
		pScreen->PaintWindowBackground = marcPrevPaintBackground;
		pScreen->PaintWindowBorder     = marcPrevPaintBorder;
		pScreen->CopyWindow	       = marcPrevCopyWindow;
		pScreen->ClearToBackground     = marcPrevClearToBackground;
		pScreen->RestoreAreas	       = marcPrevRestoreAreas;
		pScreen->ExposeCopy	       = marcPrevExposeCopy;
		pScreen->DisplayCursor	       = marcPrevDisplayCursor;
		pScreen->SetCursorPosition     = marcPrevSetCursorPosition;
		marcPrevCreateGC	       = NULL;
	}
	marcInstalledMap = NULL;
	marcForceFlush	 = TRUE;
	if(marcBits) memset(marcBits, 0, marcPitch * marcHeight);
	if(marcPrevCloseScreen) return (*marcPrevCloseScreen)(i, pScreen);
	return TRUE;
}

static Bool
marcSaveScreen(ScreenPtr pScreen, int on) {
	(void)pScreen;
	if(on == SCREEN_SAVER_FORCER) SetTimeSinceLastInputEvent();
	return TRUE;
}

static Bool
marcCursorOffScreen(ScreenPtr* ppScreen, int* px, int* py) {
	(void)ppScreen;
	(void)px;
	(void)py;
	return FALSE;
}

static void
marcCrossScreen(ScreenPtr pScreen, Bool entering) {
	(void)pScreen;
	(void)entering;
}

static void
marcWarpCursor(ScreenPtr pScreen, int x, int y) {
	extern void miPointerWarpCursor(ScreenPtr pScreen, int x, int y);
	miPointerWarpCursor(pScreen, x, y);
}

static Bool
marcScreenInit(int index, ScreenPtr pScreen, int argc, char** argv) {
	static miPointerScreenFuncRec pointerFuncs = {
	    marcCursorOffScreen, marcCrossScreen, marcWarpCursor, 0, 0};
	(void)index;
	(void)argc;
	(void)argv;
	if(!marcBits) {
		marcPitch = (marcDepth == 24) ? marcWidth * 4 : (marcDepth == 16) ? marcWidth * 2
							    : (marcDepth == 8)	  ? marcWidth
										  : (marcWidth + 7) / 8;
		if(marcFbFd >= 0 && marcFb.pitch == marcPitch &&
		   (marcDepth == marcFb.bpp || (marcDepth == 24 && marcFb.bpp == 32))) {
			struct mmap_seg seg;
			seg.vaddr  = 0;
			seg.offset = 0;
			seg.filesz = marcPitch * marcHeight;
			seg.memsz  = marcPitch * marcHeight;
			seg.prot   = PROT_READ | PROT_WRITE;
			marcBits   = (unsigned char*)mmap(marcFbFd, seg.memsz, &seg, 1);
			if(marcBits) marcDirect = 1;
		}
		if(!marcBits) {
			int i;
			marcBits    = (unsigned char*)xalloc(marcPitch * marcHeight);
			marcDirtyX1 = (short*)xalloc(sizeof(short) * marcHeight);
			marcDirtyX2 = (short*)xalloc(sizeof(short) * marcHeight);
			marcRow	    = (unsigned char*)xalloc(marcFbFd >= 0 ? marcFb.pitch
									   : marcWidth * 4);
			if(!marcBits || !marcDirtyX1 || !marcDirtyX2 || !marcRow)
				return FALSE;
			memset(marcBits, 0, marcPitch * marcHeight);
			for(i = 0; i < marcHeight; i++) {
				marcDirtyX1[i] = marcWidth;
				marcDirtyX2[i] = 0;
			}
			marcDirtyBytes = 0;
			marcForceFlush = TRUE;
		}
		memset(marcBits, 0, marcPitch * marcHeight);
	}
	pScreen->SaveScreen = marcSaveScreen;
	if(marcDepth > 8) {
		unsigned long* rmask = marcDepth == 24 ? &cfb32VisualRedMask : &cfb16VisualRedMask;
		unsigned long* gmask = marcDepth == 24 ? &cfb32VisualGreenMask : &cfb16VisualGreenMask;
		unsigned long* bmask = marcDepth == 24 ? &cfb32VisualBlueMask : &cfb16VisualBlueMask;
		Bool (*screenInit)(ScreenPtr, pointer, int, int, int, int, int) =
		    marcDepth == 24 ? cfb32ScreenInit : cfb16ScreenInit;
		Bool (*createDefColormap)(ScreenPtr) =
		    marcDepth == 24 ? cfb32CreateDefColormap : cfb16CreateDefColormap;
		*rmask = ((1UL << marcFb.red_mask_size) - 1) << marcFb.red_mask_pos;
		*gmask = ((1UL << marcFb.green_mask_size) - 1) << marcFb.green_mask_pos;
		*bmask = ((1UL << marcFb.blue_mask_size) - 1) << marcFb.blue_mask_pos;
		if(!screenInit(pScreen, marcBits, marcWidth, marcHeight,
			       75, 75, marcWidth)) return FALSE;
		pScreen->InstallColormap	= marcInstallColormap;
		pScreen->UninstallColormap	= marcUninstallColormap;
		pScreen->ListInstalledColormaps = marcListInstalledColormaps;
		pScreen->StoreColors		= marcStoreColors;
		miDCInitialize(pScreen, &pointerFuncs);
		if(!marcWrapScreen(pScreen)) return FALSE;
		marcPrevCloseScreen  = pScreen->CloseScreen;
		pScreen->CloseScreen = marcCloseScreen;
		return createDefColormap(pScreen);
	}
	if(marcDepth == 8) {
		if(!cfbScreenInit(pScreen, marcBits, marcWidth, marcHeight,
				  75, 75, marcWidth)) return FALSE;
		pScreen->InstallColormap	= marcInstallColormap;
		pScreen->UninstallColormap	= marcUninstallColormap;
		pScreen->ListInstalledColormaps = marcListInstalledColormaps;
		pScreen->StoreColors		= marcStoreColors;
		miDCInitialize(pScreen, &pointerFuncs);
		if(!marcWrapScreen(pScreen)) return FALSE;
		marcPrevCloseScreen  = pScreen->CloseScreen;
		pScreen->CloseScreen = marcCloseScreen;
		marcUpdateColormap();
		return cfbCreateDefColormap(pScreen);
	}
	pScreen->whitePixel = 0;
	pScreen->blackPixel = 1;
	if(!mfbScreenInit(pScreen, marcBits, marcWidth, marcHeight,
			  75, 75, marcWidth)) return FALSE;
	miDCInitialize(pScreen, &pointerFuncs);
	if(!marcWrapScreen(pScreen)) return FALSE;
	marcPrevCloseScreen  = pScreen->CloseScreen;
	pScreen->CloseScreen = marcCloseScreen;
	marcUpdateColormap();
	return mfbCreateDefColormap(pScreen);
}

static Bool
marcMasksFit(int limit) {
	unsigned long r, g, b;
	if(!marcFb.red_mask_size || !marcFb.green_mask_size ||
	   !marcFb.blue_mask_size) return FALSE;
	if(marcFb.red_mask_pos + marcFb.red_mask_size > limit ||
	   marcFb.green_mask_pos + marcFb.green_mask_size > limit ||
	   marcFb.blue_mask_pos + marcFb.blue_mask_size > limit)
		return FALSE;
	r = ((1UL << marcFb.red_mask_size) - 1) << marcFb.red_mask_pos;
	g = ((1UL << marcFb.green_mask_size) - 1) << marcFb.green_mask_pos;
	b = ((1UL << marcFb.blue_mask_size) - 1) << marcFb.blue_mask_pos;
	return !(r & g) && !(r & b) && !(g & b);
}

void InitOutput(ScreenInfo* pScreenInfo, int argc, char** argv) {
	static PixmapFormatRec formats8[] = {
	    {1, 1, BITMAP_SCANLINE_PAD},
	    {8, 8, BITMAP_SCANLINE_PAD}};
	static PixmapFormatRec formats16[] = {
	    {1, 1, BITMAP_SCANLINE_PAD},
	    {16, 16, BITMAP_SCANLINE_PAD}};
	static PixmapFormatRec formats24[] = {
	    {1, 1, BITMAP_SCANLINE_PAD},
	    {24, 32, BITMAP_SCANLINE_PAD}};
	PixmapFormatRec* formats = formats8;
	int		 i;
	if(marcFbFd < 0) {
		marcFbFd = open("/dev/fb0", O_RDWR);
		if(marcFbFd < 0 && errno == EBUSY)
			FatalError("/dev/fb0 busy (another writer)\n");
		if(marcFbFd >= 0) {
			if(ioctl(marcFbFd, FBIOGETINFO, &marcFb) < 0) {
				close(marcFbFd);
				marcFbFd = -1;
			} else {
				marcWidth  = marcFb.width;
				marcHeight = marcFb.height;
				marcDepth  = (marcFb.bpp == 1) ? 1 : 8;
				if(marcFb.bpp == 16 && marcMasksFit(16)) marcDepth = 16;
				else if((marcFb.bpp == 24 || marcFb.bpp == 32) &&
					marcMasksFit(24))
					marcDepth = 24;
			}
		}
	}
	if(marcForceDepth) marcDepth = marcForceDepth;
	pScreenInfo->imageByteOrder	= IMAGE_BYTE_ORDER;
	pScreenInfo->bitmapScanlineUnit = BITMAP_SCANLINE_UNIT;
	pScreenInfo->bitmapScanlinePad	= BITMAP_SCANLINE_PAD;
	pScreenInfo->bitmapBitOrder	= BITMAP_BIT_ORDER;
	if(marcDepth == 16) formats = formats16;
	if(marcDepth == 24) formats = formats24;
	pScreenInfo->numPixmapFormats = (marcDepth == 1) ? 1 : 2;
	for(i = 0; i < pScreenInfo->numPixmapFormats; i++) pScreenInfo->formats[i] = formats[i];
	/* handler list is freed each server generation (xdm reset) */
	RegisterBlockAndWakeupHandlers(marcBlockHandler,
				       marcWakeupHandler, (pointer)NULL);
	AddScreen(marcScreenInit, argc, argv);
}

extern void mieqEnqueue(xEvent* e);
extern void miPointerDeltaCursor(int dx, int dy, unsigned long time);
extern void miPointerPosition(int* x, int* y);
extern void AddEnabledDevice(int fd);
extern void RemoveEnabledDevice(int fd);

#define MARC_KC(sc)    (8 + (sc))
#define MARC_KC_EXT(n) (104 + (n))
#define MARC_KC_MAX    MARC_KC_EXT(18)
enum {
	MARC_EXT_RCTRL,
	MARC_EXT_RALT,
	MARC_EXT_KP_ENTER,
	MARC_EXT_KP_DIVIDE,
	MARC_EXT_HOME,
	MARC_EXT_UP,
	MARC_EXT_PRIOR,
	MARC_EXT_LEFT,
	MARC_EXT_RIGHT,
	MARC_EXT_END,
	MARC_EXT_DOWN,
	MARC_EXT_NEXT,
	MARC_EXT_INSERT,
	MARC_EXT_DELETE,
	MARC_EXT_PRINT,
	MARC_EXT_PAUSE,
	MARC_EXT_SUPER_L,
	MARC_EXT_SUPER_R,
	MARC_EXT_MENU
};

static struct {
	unsigned char sc;
	KeySym	      sym[2];
} marcLayout[] = {
    {0x01, {XK_Escape, 0}},
    {0x02, {XK_1, XK_exclam}},
    {0x03, {XK_2, XK_at}},
    {0x04, {XK_3, XK_numbersign}},
    {0x05, {XK_4, XK_dollar}},
    {0x06, {XK_5, XK_percent}},
    {0x07, {XK_6, XK_asciicircum}},
    {0x08, {XK_7, XK_ampersand}},
    {0x09, {XK_8, XK_asterisk}},
    {0x0a, {XK_9, XK_parenleft}},
    {0x0b, {XK_0, XK_parenright}},
    {0x0c, {XK_minus, XK_underscore}},
    {0x0d, {XK_equal, XK_plus}},
    {0x0e, {XK_BackSpace, 0}},
    {0x0f, {XK_Tab, 0}},
    {0x10, {XK_q, XK_Q}},
    {0x11, {XK_w, XK_W}},
    {0x12, {XK_e, XK_E}},
    {0x13, {XK_r, XK_R}},
    {0x14, {XK_t, XK_T}},
    {0x15, {XK_y, XK_Y}},
    {0x16, {XK_u, XK_U}},
    {0x17, {XK_i, XK_I}},
    {0x18, {XK_o, XK_O}},
    {0x19, {XK_p, XK_P}},
    {0x1a, {XK_bracketleft, XK_braceleft}},
    {0x1b, {XK_bracketright, XK_braceright}},
    {0x1c, {XK_Return, 0}},
    {0x1d, {XK_Control_L, 0}},
    {0x1e, {XK_a, XK_A}},
    {0x1f, {XK_s, XK_S}},
    {0x20, {XK_d, XK_D}},
    {0x21, {XK_f, XK_F}},
    {0x22, {XK_g, XK_G}},
    {0x23, {XK_h, XK_H}},
    {0x24, {XK_j, XK_J}},
    {0x25, {XK_k, XK_K}},
    {0x26, {XK_l, XK_L}},
    {0x27, {XK_semicolon, XK_colon}},
    {0x28, {XK_apostrophe, XK_quotedbl}},
    {0x29, {XK_grave, XK_asciitilde}},
    {0x2a, {XK_Shift_L, 0}},
    {0x2b, {XK_backslash, XK_bar}},
    {0x2c, {XK_z, XK_Z}},
    {0x2d, {XK_x, XK_X}},
    {0x2e, {XK_c, XK_C}},
    {0x2f, {XK_v, XK_V}},
    {0x30, {XK_b, XK_B}},
    {0x31, {XK_n, XK_N}},
    {0x32, {XK_m, XK_M}},
    {0x33, {XK_comma, XK_less}},
    {0x34, {XK_period, XK_greater}},
    {0x35, {XK_slash, XK_question}},
    {0x36, {XK_Shift_R, 0}},
    {0x37, {XK_KP_Multiply, 0}},
    {0x38, {XK_Alt_L, 0}},
    {0x39, {XK_space, 0}},
    {0x3a, {XK_Caps_Lock, 0}},
    {0x3b, {XK_F1, 0}},
    {0x3c, {XK_F2, 0}},
    {0x3d, {XK_F3, 0}},
    {0x3e, {XK_F4, 0}},
    {0x3f, {XK_F5, 0}},
    {0x40, {XK_F6, 0}},
    {0x41, {XK_F7, 0}},
    {0x42, {XK_F8, 0}},
    {0x43, {XK_F9, 0}},
    {0x44, {XK_F10, 0}},
    {0x45, {XK_Num_Lock, 0}},
    {0x46, {XK_Scroll_Lock, 0}},
    {0x47, {XK_Home, XK_KP_7}},
    {0x48, {XK_Up, XK_KP_8}},
    {0x49, {XK_Prior, XK_KP_9}},
    {0x4a, {XK_KP_Subtract, 0}},
    {0x4b, {XK_Left, XK_KP_4}},
    {0x4c, {XK_Begin, XK_KP_5}},
    {0x4d, {XK_Right, XK_KP_6}},
    {0x4e, {XK_KP_Add, 0}},
    {0x4f, {XK_End, XK_KP_1}},
    {0x50, {XK_Down, XK_KP_2}},
    {0x51, {XK_Next, XK_KP_3}},
    {0x52, {XK_Insert, XK_KP_0}},
    {0x53, {XK_Delete, XK_KP_Decimal}},
    {0x56, {XK_less, XK_greater}},
    {0x57, {XK_F11, 0}},
    {0x58, {XK_F12, 0}}};
static KeySym marcExtLayout[] = {
    XK_Control_R, XK_Alt_R, XK_KP_Enter, XK_KP_Divide,
    XK_Home, XK_Up, XK_Prior, XK_Left,
    XK_Right, XK_End, XK_Down, XK_Next,
    XK_Insert, XK_Delete, XK_Print, XK_Pause,
    XK_Super_L, XK_Super_R, XK_Menu};

static int	      marcKbdFd	  = -1;
static int	      marcMouseFd = -1;
static struct termios marcOldTermios;
static int	      marcTermiosSaved;
static int	      marcModHeld; /* ShiftMask|ControlMask|Mod1Mask */
static int	      marcEscNum;
static int	      marcKbdRaw;
static int	      marcKbdADB;
static int	      marcScanExt;
static int	      marcScanE1;
static unsigned char  marcKeyDown[256];
static unsigned char  marcKeyMapped[256];
static int	      marcCapsLock;
static int	      marcNumLock;
static int	      marcAutoRepeat = TRUE;
static struct {
	unsigned char keycode;
	unsigned char shift;
} marcCharKey[128];
static unsigned char  marcMouseBuf[3];
static int	      marcMouseCount;
static int	      marcMouseButtons;
static int	      marcMouseADB;
static int	      marcMouseSerial;
static int	      marcMouseSerialForce; /* -mouse serial */
static struct termios marcMouseOldTermios;
static int	      marcMouseTermiosSaved;
static unsigned char  marcADBBuf[2];
static int	      marcADBCount;

static void
marcEnqueue(int type, int detail) {
	xEvent e;
	int    x, y;
	memset(&e, 0, sizeof(e));
	e.u.u.type		  = type;
	e.u.u.detail		  = detail;
	e.u.keyButtonPointer.time = GetTimeInMillis();
	miPointerPosition(&x, &y);
	e.u.keyButtonPointer.rootX = x;
	e.u.keyButtonPointer.rootY = y;
	mieqEnqueue(&e);
}

static void
marcSyncModifiers(int want) {
	static struct {
		int mask;
		int keycode;
	} mods[3] = {
	    {ShiftMask, MARC_KC(0x2a)},
	    {ControlMask, MARC_KC(0x1d)},
	    {Mod1Mask, MARC_KC(0x38)}};
	int i;
	for(i = 0; i < 3; i++) {
		if((want & mods[i].mask) && !(marcModHeld & mods[i].mask))
			marcEnqueue(KeyPress, mods[i].keycode);
		if(!(want & mods[i].mask) && (marcModHeld & mods[i].mask))
			marcEnqueue(KeyRelease, mods[i].keycode);
	}
	marcModHeld = want;
}

static void
marcKey(int keycode, int mods) {
	marcSyncModifiers(mods);
	marcEnqueue(KeyPress, keycode);
	marcEnqueue(KeyRelease, keycode);
}

static int
marcFunctionKey(int n) {
	if(n < 10) return MARC_KC(0x3b + n);
	return MARC_KC(0x57 + n - 10);
}

static void
marcEscTimeout(pointer pTimeout) {
	if(marcEscState != 1) return;
	if(GetTimeInMillis() - marcEscTime > 100) {
		marcEscState = 0;
		marcKey(MARC_KC(0x01), 0);
	} else if(pTimeout) {
		struct timeval* tv = (struct timeval*)pTimeout;
		if(tv->tv_sec > 0 || tv->tv_usec > 100000) {
			tv->tv_sec  = 0;
			tv->tv_usec = 100000;
		}
	}
}

static void
marcChar(int c, int mods) {
	if(marcCharKey[c].shift) mods |= ShiftMask;
	if(marcCharKey[c].keycode) marcKey(marcCharKey[c].keycode, mods);
}

static void
marcByte(int c, int alt) {
	int mods = alt ? Mod1Mask : 0;
	if(c >= 0x20 && c < 0x7f) {
		marcChar(c, mods);
	} else if(c == '\r' || c == '\n') {
		marcKey(MARC_KC(0x1c), mods);
	} else if(c == '\t') {
		marcKey(MARC_KC(0x0f), mods);
	} else if(c == 0x7f) {
		marcKey(MARC_KC(0x0e), mods);
	} else if(c == 0) {
		marcChar(' ', mods | ControlMask);
	} else if(c >= 1 && c <= 26) {
		marcChar('a' + c - 1, mods | ControlMask);
	} else if(c >= 0x1c && c <= 0x1f) {
		marcChar("\\]^_"[c - 0x1c], mods | ControlMask);
	}
}

static void
marcEscFinal(int c) {
	switch(c) {
	case 'A':
		marcKey(MARC_KC_EXT(MARC_EXT_UP), 0);
		break;
	case 'B':
		marcKey(MARC_KC_EXT(MARC_EXT_DOWN), 0);
		break;
	case 'C':
		marcKey(MARC_KC_EXT(MARC_EXT_RIGHT), 0);
		break;
	case 'D':
		marcKey(MARC_KC_EXT(MARC_EXT_LEFT), 0);
		break;
	case 'H':
		marcKey(MARC_KC_EXT(MARC_EXT_HOME), 0);
		break;
	case 'F':
		marcKey(MARC_KC_EXT(MARC_EXT_END), 0);
		break;
	case 'P':
	case 'Q':
	case 'R':
	case 'S':
		marcKey(marcFunctionKey(c - 'P'), 0);
		break;
	}
}

static void
marcEscNumFinal(int num, int c) {
	if(c != '~') return;
	switch(num) {
	case 2:
		marcKey(MARC_KC_EXT(MARC_EXT_INSERT), 0);
		break;
	case 3:
		marcKey(MARC_KC_EXT(MARC_EXT_DELETE), 0);
		break;
	case 5:
		marcKey(MARC_KC_EXT(MARC_EXT_PRIOR), 0);
		break;
	case 6:
		marcKey(MARC_KC_EXT(MARC_EXT_NEXT), 0);
		break;
	case 15:
		marcKey(marcFunctionKey(4), 0);
		break;
	case 17:
		marcKey(marcFunctionKey(5), 0);
		break;
	case 18:
		marcKey(marcFunctionKey(6), 0);
		break;
	case 19:
		marcKey(marcFunctionKey(7), 0);
		break;
	case 20:
		marcKey(marcFunctionKey(8), 0);
		break;
	case 21:
		marcKey(marcFunctionKey(9), 0);
		break;
	case 23:
		marcKey(marcFunctionKey(10), 0);
		break;
	case 24:
		marcKey(marcFunctionKey(11), 0);
		break;
	}
}

static void
marcKbdByte(int c) {
	switch(marcEscState) {
	case 1: /* ESC */
		marcEscState = 0;
		if(c == '[') {
			marcEscState = 2;
			return;
		}
		if(c == 'O') {
			marcEscState = 3;
			return;
		}
		if(c == 0x1b) {
			marcKey(MARC_KC(0x01), 0);
			return;
		}
		marcByte(c, 1); /* Alt+key */
		return;
	case 2: /* ESC [ */
		if(c >= '0' && c <= '9') {
			marcEscState = 4;
			marcEscNum   = c - '0';
			return;
		}
		marcEscState = 0;
		marcEscFinal(c);
		return;
	case 3: /* ESC O */
		marcEscState = 0;
		marcEscFinal(c);
		return;
	case 4: /* ESC [ digits */
		if(c >= '0' && c <= '9') {
			marcEscNum = marcEscNum * 10 + c - '0';
			return;
		}
		marcEscState = 0;
		marcEscNumFinal(marcEscNum, c);
		return;
	}
	if(c == 0x1b) {
		marcEscState = 1;
		marcEscTime  = GetTimeInMillis();
		return;
	}
	marcByte(c, 0);
}

static int
marcScanKeycode(int code, int ext) {
	if(!ext) {
		int keycode = MARC_KC(code);
		return marcKeyMapped[keycode] ? keycode : 0;
	}
	switch(code) {
	case 0x1d:
		return MARC_KC_EXT(MARC_EXT_RCTRL);
	case 0x38:
		return MARC_KC_EXT(MARC_EXT_RALT);
	case 0x1c:
		return MARC_KC_EXT(MARC_EXT_KP_ENTER);
	case 0x35:
		return MARC_KC_EXT(MARC_EXT_KP_DIVIDE);
	case 0x47:
		return MARC_KC_EXT(MARC_EXT_HOME);
	case 0x48:
		return MARC_KC_EXT(MARC_EXT_UP);
	case 0x49:
		return MARC_KC_EXT(MARC_EXT_PRIOR);
	case 0x4b:
		return MARC_KC_EXT(MARC_EXT_LEFT);
	case 0x4d:
		return MARC_KC_EXT(MARC_EXT_RIGHT);
	case 0x4f:
		return MARC_KC_EXT(MARC_EXT_END);
	case 0x50:
		return MARC_KC_EXT(MARC_EXT_DOWN);
	case 0x51:
		return MARC_KC_EXT(MARC_EXT_NEXT);
	case 0x52:
		return MARC_KC_EXT(MARC_EXT_INSERT);
	case 0x53:
		return MARC_KC_EXT(MARC_EXT_DELETE);
	case 0x37:
		return MARC_KC_EXT(MARC_EXT_PRINT);
	case 0x5b:
		return MARC_KC_EXT(MARC_EXT_SUPER_L);
	case 0x5c:
		return MARC_KC_EXT(MARC_EXT_SUPER_R);
	case 0x5d:
		return MARC_KC_EXT(MARC_EXT_MENU);
	}
	return 0;
}

static void
marcLockKey(int keycode, int* lock, int released) {
	if(released) {
		marcKeyDown[keycode] = 0;
		return;
	}
	if(marcKeyDown[keycode]) return; /* autorepeat */
	marcKeyDown[keycode] = 1;
	*lock		     = !*lock;
	marcEnqueue(*lock ? KeyPress : KeyRelease, keycode);
}

static void
marcScanByte(int c) {
	int code, ext, released, keycode;
	if(marcScanE1 > 0) { /* Pause: E1 1D 45 E1 9D C5 */
		if(--marcScanE1 == 0) {
			marcEnqueue(KeyPress, MARC_KC_EXT(MARC_EXT_PAUSE));
			marcEnqueue(KeyRelease, MARC_KC_EXT(MARC_EXT_PAUSE));
		}
		return;
	}
	if(c == 0xe1) {
		marcScanExt = 0;
		marcScanE1  = 5;
		return;
	}
	if(c == 0xe0) {
		marcScanExt = 1;
		return;
	}
	if(c == 0xfa || c == 0xfe || c == 0xfc || c == 0xfd ||
	   c == 0xee || c == 0x00 || c == 0xff) {
		marcScanExt = 0;
		return;
	}
	released    = (c & 0x80) != 0;
	code	    = c & 0x7f;
	ext	    = marcScanExt;
	marcScanExt = 0;
	keycode	    = marcScanKeycode(code, ext);
	if(!keycode) return;
	if(keycode == MARC_KC(0x3a)) {
		marcLockKey(keycode, &marcCapsLock, released);
		return;
	}
	if(keycode == MARC_KC(0x45)) {
		marcLockKey(keycode, &marcNumLock, released);
		return;
	}
	if(!released) {
		if(marcKeyDown[keycode] && !marcAutoRepeat) return;
		marcKeyDown[keycode] = 1;
		marcEnqueue(KeyPress, keycode);
	} else {
		if(!marcKeyDown[keycode]) return;
		marcKeyDown[keycode] = 0;
		marcEnqueue(KeyRelease, keycode);
	}
}

static const unsigned short marcADBKey[128] = {
    [0x00] = 0x1e, [0x01] = 0x1f, [0x02] = 0x20, [0x03] = 0x21, [0x04] = 0x23, [0x05] = 0x22, [0x06] = 0x2c, [0x07] = 0x2d, [0x08] = 0x2e, [0x09] = 0x2f, [0x0b] = 0x30, [0x0c] = 0x10, [0x0d] = 0x11, [0x0e] = 0x12, [0x0f] = 0x13, [0x10] = 0x15, [0x11] = 0x14, [0x12] = 0x02, [0x13] = 0x03, [0x14] = 0x04, [0x15] = 0x05, [0x16] = 0x07, [0x17] = 0x06, [0x18] = 0x0d, [0x19] = 0x0a, [0x1a] = 0x08, [0x1b] = 0x0c, [0x1c] = 0x09, [0x1d] = 0x0b, [0x1e] = 0x1b, [0x1f] = 0x18, [0x20] = 0x16, [0x21] = 0x1a, [0x22] = 0x17, [0x23] = 0x19, [0x24] = 0x1c, [0x25] = 0x26, [0x26] = 0x24, [0x27] = 0x28, [0x28] = 0x25, [0x29] = 0x27, [0x2a] = 0x2b, [0x2b] = 0x33, [0x2c] = 0x35, [0x2d] = 0x31, [0x2e] = 0x32, [0x2f] = 0x34, [0x30] = 0x0f, [0x31] = 0x39, [0x32] = 0x29, [0x33] = 0x0e, [0x34] = 0xe01c, [0x35] = 0x01, [0x36] = 0x1d, [0x37] = 0xe05b, [0x38] = 0x2a, [0x39] = 0x3a, [0x3a] = 0x38, [0x3b] = 0xe04b, [0x3c] = 0xe04d, [0x3d] = 0xe050, [0x3e] = 0xe048, [0x41] = 0x53, [0x43] = 0x37, [0x45] = 0x4e, [0x47] = 0x45, [0x4b] = 0xe035, [0x4c] = 0xe01c, [0x4e] = 0x4a, [0x51] = 0x59, [0x52] = 0x52, [0x53] = 0x4f, [0x54] = 0x50, [0x55] = 0x51, [0x56] = 0x4b, [0x57] = 0x4c, [0x58] = 0x4d, [0x59] = 0x47, [0x5b] = 0x48, [0x5c] = 0x49, [0x60] = 0x3f, [0x61] = 0x40, [0x62] = 0x41, [0x63] = 0x3d, [0x64] = 0x42, [0x65] = 0x43, [0x67] = 0x57, [0x69] = 0xe037, [0x6b] = 0x46, [0x6d] = 0x44, [0x6f] = 0x58, [0x72] = 0xe052, [0x73] = 0xe047, [0x74] = 0xe049, [0x75] = 0xe053, [0x76] = 0x3e, [0x77] = 0xe04f, [0x78] = 0x3c, [0x79] = 0xe051, [0x7a] = 0x3b, [0x7b] = 0x36, [0x7c] = 0xe038, [0x7d] = 0xe01d, [0x7e] = 0xe05c};

static void
marcADBScanByte(int c) {
	int released = (c & 0x80) != 0;
	int pc	     = marcADBKey[c & 0x7f];
	if(!pc) return;
	if((pc >> 8) == 0xe0) marcScanByte(0xe0);
	pc &= 0xff;
	marcScanByte(released ? (pc | 0x80) : pc);
}

static void
marcReadKeyboard(void) {
	unsigned char buf[64];
	int	      n, i, avail;
	if(marcKbdFd < 0) return;
	while(ioctl(marcKbdFd, FIONREAD, &avail) == 0 && avail > 0) {
		if(avail > (int)sizeof(buf)) avail = sizeof(buf);
		n = read(marcKbdFd, buf, avail);
		if(n <= 0) break;
		for(i = 0; i < n; i++) {
			if(marcKbdADB) marcADBScanByte(buf[i]);
			else if(marcKbdRaw)
				marcScanByte(buf[i]);
			else
				marcKbdByte(buf[i]);
		}
	}
}

static void
marcMousePacket(unsigned char* p) {
	int	   dx, dy, buttons, changed, i;
	static int map[3] = {1, 3, 2}; /* PS/2 L,R,M -> X 1,3,2 */
	dx		  = p[1] - ((p[0] & 0x10) << 4);
	dy		  = -((int)p[2] - ((p[0] & 0x20) << 3));
	if(dx || dy)
		miPointerDeltaCursor(dx, dy, GetTimeInMillis());
	buttons = p[0] & 7;
	changed = buttons ^ marcMouseButtons;
	for(i = 0; i < 3; i++) {
		if(changed & (1 << i))
			marcEnqueue((buttons & (1 << i)) ? ButtonPress : ButtonRelease,
				    map[i]);
	}
	marcMouseButtons = buttons;
}

static void
marcADBPacket(unsigned char* p) {
	int dx, dy, buttons, changed;
	dx	= (p[1] & 0x3f) - ((p[1] & 0x40) ? 0x40 : 0);
	dy	= (p[0] & 0x3f) - ((p[0] & 0x40) ? 0x40 : 0);
	buttons = (p[0] & 0x80) ? 0 : 1;
	if(dx || dy)
		miPointerDeltaCursor(dx, dy, GetTimeInMillis());
	changed = buttons ^ marcMouseButtons;
	if(changed & 1)
		marcEnqueue(buttons ? ButtonPress : ButtonRelease, 1);
	marcMouseButtons = buttons;
}

/* Microsoft serial mouse */
static void
marcSerialPacket(unsigned char* p) {
	int	   dx, dy, buttons, changed, i;
	static int map[2] = {1, 3}; /* L,R -> X 1,3 */
	dx		  = ((p[0] & 0x03) << 6) | (p[1] & 0x3f);
	if(dx & 0x80) dx -= 0x100;
	dy = ((p[0] & 0x0c) << 4) | (p[2] & 0x3f);
	if(dy & 0x80) dy -= 0x100;
	if(dx || dy)
		miPointerDeltaCursor(dx, dy, GetTimeInMillis());
	buttons = ((p[0] & 0x20) ? 1 : 0) | ((p[0] & 0x10) ? 2 : 0);
	changed = buttons ^ marcMouseButtons;
	for(i = 0; i < 2; i++) {
		if(changed & (1 << i))
			marcEnqueue((buttons & (1 << i)) ? ButtonPress : ButtonRelease,
				    map[i]);
	}
	marcMouseButtons = buttons;
}

static void
marcReadMouse(void) {
	unsigned char buf[64];
	int	      n, i, avail;
	if(marcMouseFd < 0) return;
	while(ioctl(marcMouseFd, FIONREAD, &avail) == 0 && avail > 0) {
		if(avail > (int)sizeof(buf)) avail = sizeof(buf);
		n = read(marcMouseFd, buf, avail);
		if(n <= 0) break;
		for(i = 0; i < n; i++) {
			if(marcMouseADB) {
				marcADBBuf[marcADBCount++] = buf[i];
				if(marcADBCount == 2) {
					marcADBPacket(marcADBBuf);
					marcADBCount = 0;
				}
				continue;
			}
			if(marcMouseSerial) {
				if(marcMouseCount == 0 && !(buf[i] & 0x40)) continue;
				marcMouseBuf[marcMouseCount++] = buf[i] & 0x7f;
				if(marcMouseCount == 3) {
					marcSerialPacket(marcMouseBuf);
					marcMouseCount = 0;
				}
				continue;
			}
			if(marcMouseCount == 0 && !(buf[i] & 8)) continue;
			marcMouseBuf[marcMouseCount++] = buf[i];
			if(marcMouseCount == 3) {
				marcMousePacket(marcMouseBuf);
				marcMouseCount = 0;
			}
		}
	}
}

static void
marcReleaseInput(void) {
	int i;
	if(marcKbdRaw) {
		for(i = 8; i <= MARC_KC_MAX; i++) {
			if(marcKeyDown[i] && i != MARC_KC(0x3a) && i != MARC_KC(0x45))
				marcEnqueue(KeyRelease, i);
			marcKeyDown[i] = 0;
		}
		if(marcCapsLock) marcEnqueue(KeyRelease, MARC_KC(0x3a));
		if(marcNumLock) marcEnqueue(KeyRelease, MARC_KC(0x45));
		marcCapsLock = 0;
		marcNumLock  = 0;
		marcScanExt  = 0;
		marcScanE1   = 0;
	}
	if(marcKbdFd >= 0) {
		RemoveEnabledDevice(marcKbdFd);
		if(marcTermiosSaved)
			tcsetattr(marcKbdFd, TCSANOW, &marcOldTermios);
		marcTermiosSaved = 0;
		close(marcKbdFd);
		marcKbdFd = -1;
	}
	if(marcMouseFd >= 0) {
		RemoveEnabledDevice(marcMouseFd);
		if(marcMouseTermiosSaved)
			tcsetattr(marcMouseFd, TCSANOW, &marcMouseOldTermios);
		marcMouseTermiosSaved = 0;
		close(marcMouseFd);
		marcMouseFd = -1;
	}
	marcSyncModifiers(0);
	marcEscState	 = 0;
	marcMouseCount	 = 0;
	marcADBCount	 = 0;
	marcMouseButtons = 0;
}

static void
marcOpenKeyboard(void) {
	struct termios raw;
	if(marcKbdFd >= 0) return;
	marcKbdFd = open("/dev/adbkbd", O_RDONLY | O_NONBLOCK);
	if(marcKbdFd >= 0) {
		marcKbdADB = 1;
		ErrorF("marcddx: keyboard /dev/adbkbd (raw ADB)\n");
		AddEnabledDevice(marcKbdFd);
		return;
	}
	marcKbdADB = 0;
	marcKbdFd  = open("/dev/pckbd", O_RDONLY | O_NONBLOCK);
	if(marcKbdFd >= 0) {
		marcKbdRaw = 1;
		ErrorF("marcddx: keyboard /dev/pckbd (raw scancode)\n");
		AddEnabledDevice(marcKbdFd);
		return;
	}
	marcKbdRaw = 0;
	marcKbdFd  = open("/dev/tty0", O_RDONLY | O_NONBLOCK);
	if(marcKbdFd < 0) {
		ErrorF("marcddx: cannot open /dev/tty0\n");
		return;
	}
	if(tcgetattr(marcKbdFd, &marcOldTermios) == 0) {
		raw = marcOldTermios;
		cfmakeraw(&raw);
		raw.c_cc[VMIN]	= 1; /* VMIN=0 makes tty_poll always readable */
		raw.c_cc[VTIME] = 0;
		if(tcsetattr(marcKbdFd, TCSANOW, &raw) == 0)
			marcTermiosSaved = 1;
	}
	AddEnabledDevice(marcKbdFd);
}

static void
marcOpenMouse(void) {
	struct termios raw;
	if(marcMouseFd >= 0) return;
	marcMouseADB	= 0;
	marcMouseSerial = 0;
	if(marcMouseSerialForce) goto serial;
	marcMouseFd = open("/dev/adbmouse", O_RDONLY | O_NONBLOCK);
	if(marcMouseFd >= 0) {
		marcMouseADB = 1;
		ErrorF("marcddx: mouse /dev/adbmouse (ADB)\n");
		AddEnabledDevice(marcMouseFd);
		return;
	}
	marcMouseFd = open("/dev/psaux", O_RDONLY | O_NONBLOCK);
	if(marcMouseFd >= 0) {
		ErrorF("marcddx: mouse /dev/psaux (PS/2)\n");
		AddEnabledDevice(marcMouseFd);
		return;
	}
serial:
	marcMouseFd = open("/dev/tty1", O_RDWR | O_NONBLOCK | O_NOCTTY);
	if(marcMouseFd < 0) {
		ErrorF("marcddx: cannot open /dev/adbmouse, /dev/psaux or /dev/tty1\n");
		return;
	}
	if(tcgetattr(marcMouseFd, &marcMouseOldTermios) != 0) {
		close(marcMouseFd);
		marcMouseFd = -1;
		ErrorF("marcddx: /dev/tty1 is not a tty\n");
		return;
	}
	raw = marcMouseOldTermios;
	cfmakeraw(&raw);
	raw.c_cflag &= ~(CSIZE | CSTOPB | PARENB);
	raw.c_cflag |= CS7 | CREAD | CLOCAL;
	raw.c_cc[VMIN]	= 1;
	raw.c_cc[VTIME] = 0;
	cfsetspeed(&raw, B1200);
	if(tcsetattr(marcMouseFd, TCSANOW, &raw) != 0) {
		close(marcMouseFd);
		marcMouseFd = -1;
		ErrorF("marcddx: cannot set /dev/tty1 to 1200 7N1\n");
		return;
	}
	marcMouseTermiosSaved = 1;
	tcflush(marcMouseFd, TCIFLUSH);
	marcMouseSerial = 1;
	ErrorF("marcddx: mouse /dev/tty1 (Microsoft serial)\n");
	AddEnabledDevice(marcMouseFd);
}

static void
marcBell(int loudness, DeviceIntPtr pDevice) {
	(void)loudness;
	(void)pDevice;
}

static void
marcKbdCtrl(DeviceIntPtr pDevice, KeybdCtrl* ctrl) {
	(void)pDevice;
	marcAutoRepeat = ctrl->autoRepeat;
}

static void
marcPtrCtrl(DeviceIntPtr pDevice, PtrCtrl* ctrl) {
	(void)pDevice;
	(void)ctrl;
}

static int
marcMouseProc(DeviceIntPtr pDevice, int what) {
	unsigned char map[4];
	switch(what) {
	case DEVICE_INIT:
		map[0] = 0;
		map[1] = 1;
		map[2] = 2;
		map[3] = 3;
		return InitPointerDeviceStruct(&pDevice->public, map, 3,
					       0, marcPtrCtrl, 0)
			   ? Success
			   : BadValue;
	case DEVICE_ON:
		marcOpenMouse();
		pDevice->public.on = TRUE;
		break;
	case DEVICE_OFF:
	case DEVICE_CLOSE:
		pDevice->public.on = FALSE;
		break;
	}
	return Success;
}

static int
marcKbdProc(DeviceIntPtr pDevice, int what) {
	static KeySym	  map[(MARC_KC_MAX - 8 + 1) * 2];
	static KeySymsRec keySyms;
	static CARD8	  modMap[256];
	int		  i, j, keycode;
	switch(what) {
	case DEVICE_INIT:
		for(i = 0; i < (MARC_KC_MAX - 8 + 1) * 2; i++)
			map[i] = XK_VoidSymbol;
		memset(marcKeyMapped, 0, sizeof(marcKeyMapped));
		memset(marcCharKey, 0, sizeof(marcCharKey));
		for(i = 0; i < sizeof(marcLayout) / sizeof(marcLayout[0]); i++) {
			keycode		       = MARC_KC(marcLayout[i].sc);
			marcKeyMapped[keycode] = 1;
			for(j = 0; j < 2; j++) {
				KeySym sym = marcLayout[i].sym[j];
				if(sym == 0) sym = marcLayout[i].sym[0];
				map[(keycode - 8) * 2 + j] = sym;
				if(sym >= 0x20 && sym < 0x7f && !marcCharKey[sym].keycode) {
					marcCharKey[sym].keycode = keycode;
					marcCharKey[sym].shift	 = j;
				}
			}
		}
		for(i = 0; i < sizeof(marcExtLayout) / sizeof(marcExtLayout[0]); i++) {
			keycode			   = MARC_KC_EXT(i);
			marcKeyMapped[keycode]	   = 1;
			map[(keycode - 8) * 2]	   = marcExtLayout[i];
			map[(keycode - 8) * 2 + 1] = marcExtLayout[i];
		}
		keySyms.map	   = map;
		keySyms.minKeyCode = 8;
		keySyms.maxKeyCode = MARC_KC_MAX;
		keySyms.mapWidth   = 2;
		memset(modMap, 0, sizeof(modMap));
		modMap[MARC_KC(0x2a)]		      = ShiftMask;
		modMap[MARC_KC(0x36)]		      = ShiftMask;
		modMap[MARC_KC(0x1d)]		      = ControlMask;
		modMap[MARC_KC_EXT(MARC_EXT_RCTRL)]   = ControlMask;
		modMap[MARC_KC(0x38)]		      = Mod1Mask;
		modMap[MARC_KC_EXT(MARC_EXT_RALT)]    = Mod1Mask;
		modMap[MARC_KC(0x3a)]		      = LockMask;
		modMap[MARC_KC(0x45)]		      = Mod2Mask;
		modMap[MARC_KC_EXT(MARC_EXT_SUPER_L)] = Mod4Mask;
		modMap[MARC_KC_EXT(MARC_EXT_SUPER_R)] = Mod4Mask;
		memset(marcKeyDown, 0, sizeof(marcKeyDown));
		marcCapsLock = 0;
		marcNumLock  = 0;
		marcScanExt  = 0;
		marcScanE1   = 0;
		marcModHeld  = 0;
		marcEscState = 0;
		return InitKeyboardDeviceStruct(&pDevice->public, &keySyms, modMap,
						marcBell, marcKbdCtrl)
			   ? Success
			   : BadValue;
	case DEVICE_ON:
		marcOpenKeyboard();
		pDevice->public.on = TRUE;
		break;
	case DEVICE_OFF:
	case DEVICE_CLOSE:
		pDevice->public.on = FALSE;
		break;
	}
	return Success;
}

void InitInput(int argc, char** argv) {
	(void)argc;
	(void)argv;
	marcPointer  = AddInputDevice(marcMouseProc, TRUE);
	marcKeyboard = AddInputDevice(marcKbdProc, TRUE);
	if(!marcPointer || !marcKeyboard)
		FatalError("failed to create input devices");
	SetTimeSinceLastInputEvent();
	RegisterPointerDevice(marcPointer);
	RegisterKeyboardDevice(marcKeyboard);
	miRegisterPointerDevice(screenInfo.screens[0], marcPointer);
	if(!mieqInit(marcKeyboard, marcPointer))
		FatalError("mieqInit failed");
}

void ProcessInputEvents(void) {
	marcReadKeyboard();
	marcReadMouse();
	mieqProcessInputEvents();
	miPointerUpdate();
}

int LegalModifier(BYTE key, DevicePtr pDev) {
	(void)key;
	(void)pDev;
	return TRUE;
}

int ddxProcessArgument(int argc, char** argv, int i) {
	if(strcmp(argv[i], "-mouse") == 0) {
		if(i + 1 >= argc) return 0;
		if(strcmp(argv[i + 1], "serial") != 0) return 0;
		marcMouseSerialForce = 1;
		return 2;
	}
	if(strcmp(argv[i], "-serialmouse") == 0) {
		marcMouseSerialForce = 1;
		return 1;
	}
	if(strcmp(argv[i], "-depth1") == 0) {
		marcForceDepth = 1;
		return 1;
	}
	if(strcmp(argv[i], "-depth8") == 0) {
		marcForceDepth = 8;
		return 1;
	}
	return 0;
}

void ddxUseMsg(void) {
	ErrorF("-depth1                1bpp mfb shadow + conversion flush, even on a colour fb\n");
	ErrorF("-depth8                8bpp shadow + conversion flush, even on a deep fb\n");
	ErrorF("-mouse serial          Microsoft serial mouse on COM1, skip PS/2 probe\n");
}

static void
marcReleaseFb(void) {
	marcReleaseInput();
	if(marcFbFd >= 0) {
		close(marcFbFd);
		marcFbFd = -1;
	}
}

void ddxGiveUp(void) {
	marcReleaseFb();
}

void AbortDDX(void) {
	marcReleaseFb();
}
