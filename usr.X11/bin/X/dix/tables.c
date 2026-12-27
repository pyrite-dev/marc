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
/* $XConsortium: tables.c,v 1.21 89/02/16 11:58:08 rws Exp $ */

#include "X.h"
#define NEED_EVENTS
#define NEED_REPLIES
#include "Xproto.h"
#include "misc.h"
#include "swaprep.h"
#include "dix.h"
#include "input.h"
#include "propertyst.h"
#include "dixfontstr.h"
#include "extnsionst.h"

int (*InitialVector[3])(ClientPtr) =
    {
	0,
	ProcInitialConnection,
	ProcEstablishConnection};

int (*ProcVector[256])(ClientPtr) =
    {
	ProcBadRequest,
	ProcCreateWindow,
	ProcChangeWindowAttributes,
	ProcGetWindowAttributes,
	ProcDestroyWindow,
	ProcDestroySubwindows, /* 5 */
	ProcChangeSaveSet,
	ProcReparentWindow,
	ProcMapWindow,
	ProcMapSubwindows,
	ProcUnmapWindow, /* 10 */
	ProcUnmapSubwindows,
	ProcConfigureWindow,
	ProcCirculateWindow,
	ProcGetGeometry,
	ProcQueryTree, /* 15 */
	ProcInternAtom,
	ProcGetAtomName,
	ProcChangeProperty,
	ProcDeleteProperty,
	ProcGetProperty, /* 20 */
	ProcListProperties,
	ProcSetSelectionOwner,
	ProcGetSelectionOwner,
	ProcConvertSelection,
	ProcSendEvent, /* 25 */
	ProcGrabPointer,
	ProcUngrabPointer,
	ProcGrabButton,
	ProcUngrabButton,
	ProcChangeActivePointerGrab, /* 30 */
	ProcGrabKeyboard,
	ProcUngrabKeyboard,
	ProcGrabKey,
	ProcUngrabKey,
	ProcAllowEvents, /* 35 */
	ProcGrabServer,
	ProcUngrabServer,
	ProcQueryPointer,
	ProcGetMotionEvents,
	ProcTranslateCoords, /* 40 */
	ProcWarpPointer,
	ProcSetInputFocus,
	ProcGetInputFocus,
	ProcQueryKeymap,
	ProcOpenFont, /* 45 */
	ProcCloseFont,
	ProcQueryFont,
	ProcQueryTextExtents,
	ProcListFonts,
	ProcListFontsWithInfo, /* 50 */
	ProcSetFontPath,
	ProcGetFontPath,
	ProcCreatePixmap,
	ProcFreePixmap,
	ProcCreateGC, /* 55 */
	ProcChangeGC,
	ProcCopyGC,
	ProcSetDashes,
	ProcSetClipRectangles,
	ProcFreeGC, /* 60 */
	ProcClearToBackground,
	ProcCopyArea,
	ProcCopyPlane,
	ProcPolyPoint,
	ProcPolyLine, /* 65 */
	ProcPolySegment,
	ProcPolyRectangle,
	ProcPolyArc,
	ProcFillPoly,
	ProcPolyFillRectangle, /* 70 */
	ProcPolyFillArc,
	ProcPutImage,
	ProcGetImage,
	ProcPolyText,
	ProcPolyText, /* 75 */
	ProcImageText8,
	ProcImageText16,
	ProcCreateColormap,
	ProcFreeColormap,
	ProcCopyColormapAndFree, /* 80 */
	ProcInstallColormap,
	ProcUninstallColormap,
	ProcListInstalledColormaps,
	ProcAllocColor,
	ProcAllocNamedColor, /* 85 */
	ProcAllocColorCells,
	ProcAllocColorPlanes,
	ProcFreeColors,
	ProcStoreColors,
	ProcStoreNamedColor, /* 90 */
	ProcQueryColors,
	ProcLookupColor,
	ProcCreateCursor,
	ProcCreateGlyphCursor,
	ProcFreeCursor, /* 95 */
	ProcRecolorCursor,
	ProcQueryBestSize,
	ProcQueryExtension,
	ProcListExtensions,
	ProcChangeKeyboardMapping, /* 100 */
	ProcGetKeyboardMapping,
	ProcChangeKeyboardControl,
	ProcGetKeyboardControl,
	ProcBell,
	ProcChangePointerControl, /* 105 */
	ProcGetPointerControl,
	ProcSetScreenSaver,
	ProcGetScreenSaver,
	ProcChangeHosts,
	ProcListHosts, /* 110 */
	ProcChangeAccessControl,
	ProcChangeCloseDownMode,
	ProcKillClient,
	ProcRotateProperties,
	ProcForceScreenSaver, /* 115 */
	ProcSetPointerMapping,
	ProcGetPointerMapping,
	ProcSetModifierMapping,
	ProcGetModifierMapping,
	0, /* 120 */
	0,
	0,
	0,
	0,
	0, /* 125 */
	0,
	ProcNoOperation};

int (*SwappedProcVector[256])(ClientPtr) =
    {
	ProcBadRequest,
	SProcCreateWindow,
	SProcChangeWindowAttributes,
	SProcResourceReq, /* GetWindowAttributes */
	SProcResourceReq, /* DestroyWindow */
	SProcResourceReq, /* 5 DestroySubwindows */
	SProcResourceReq, /* SProcChangeSaveSet, */
	SProcReparentWindow,
	SProcResourceReq, /* MapWindow */
	SProcResourceReq, /* MapSubwindows */
	SProcResourceReq, /* 10 UnmapWindow */
	SProcResourceReq, /* UnmapSubwindows */
	SProcConfigureWindow,
	SProcResourceReq, /* SProcCirculateWindow, */
	SProcResourceReq, /* GetGeometry */
	SProcResourceReq, /* 15 QueryTree */
	SProcInternAtom,
	SProcResourceReq, /* SProcGetAtomName, */
	SProcChangeProperty,
	SProcDeleteProperty,
	SProcGetProperty, /* 20 */
	SProcResourceReq, /* SProcListProperties, */
	SProcSetSelectionOwner,
	SProcResourceReq, /* SProcGetSelectionOwner, */
	SProcConvertSelection,
	SProcSendEvent, /* 25 */
	SProcGrabPointer,
	SProcResourceReq, /* SProcUngrabPointer, */
	SProcGrabButton,
	SProcUngrabButton,
	SProcChangeActivePointerGrab, /* 30 */
	SProcGrabKeyboard,
	SProcResourceReq, /* SProcUngrabKeyboard, */
	SProcGrabKey,
	SProcUngrabKey,
	SProcResourceReq, /* 35 SProcAllowEvents, */
	SProcSimpleReq,	  /* SProcGrabServer, */
	SProcSimpleReq,	  /* SProcUngrabServer, */
	SProcResourceReq, /* SProcQueryPointer, */
	SProcGetMotionEvents,
	SProcTranslateCoords, /*40 */
	SProcWarpPointer,
	SProcSetInputFocus,
	SProcSimpleReq,	  /* SProcGetInputFocus, */
	SProcSimpleReq,	  /* QueryKeymap, */
	SProcOpenFont,	  /* 45 */
	SProcResourceReq, /* SProcCloseFont, */
	SProcResourceReq, /* SProcQueryFont, */
	SProcResourceReq, /* SProcQueryTextExtents,  */
	SProcListFonts,
	SProcListFontsWithInfo, /* 50 */
	SProcSetFontPath,
	SProcSimpleReq, /* GetFontPath, */
	SProcCreatePixmap,
	SProcResourceReq, /* SProcFreePixmap, */
	SProcCreateGC,	  /* 55 */
	SProcChangeGC,
	SProcCopyGC,
	SProcSetDashes,
	SProcSetClipRectangles,
	SProcResourceReq, /* 60 SProcFreeGC, */
	SProcClearToBackground,
	SProcCopyArea,
	SProcCopyPlane,
	SProcPoly, /* PolyPoint, */
	SProcPoly, /* 65 PolyLine */
	SProcPoly, /* PolySegment, */
	SProcPoly, /* PolyRectangle, */
	SProcPoly, /* PolyArc, */
	SProcFillPoly,
	SProcPoly, /* 70 PolyFillRectangle */
	SProcPoly, /* PolyFillArc, */
	SProcPutImage,
	SProcGetImage,
	SProcPolyText,
	SProcPolyText, /* 75 */
	SProcImageText,
	SProcImageText,
	SProcCreateColormap,
	SProcResourceReq,	  /* SProcFreeColormap, */
	SProcCopyColormapAndFree, /* 80 */
	SProcResourceReq,	  /* SProcInstallColormap, */
	SProcResourceReq,	  /* SProcUninstallColormap, */
	SProcResourceReq,	  /* SProcListInstalledColormaps, */
	SProcAllocColor,
	SProcAllocNamedColor, /* 85 */
	SProcAllocColorCells,
	SProcAllocColorPlanes,
	SProcFreeColors,
	SProcStoreColors,
	SProcStoreNamedColor, /* 90 */
	SProcQueryColors,
	SProcLookupColor,
	SProcCreateCursor,
	SProcCreateGlyphCursor,
	SProcResourceReq, /* 95 SProcFreeCursor, */
	SProcRecolorCursor,
	SProcQueryBestSize,
	SProcQueryExtension,
	SProcSimpleReq,		    /* ListExtensions, */
	SProcChangeKeyboardMapping, /* 100 */
	SProcSimpleReq,		    /* GetKeyboardMapping, */
	SProcChangeKeyboardControl,
	SProcSimpleReq,		   /* GetKeyboardControl, */
	SProcSimpleReq,		   /* Bell, */
	SProcChangePointerControl, /* 105 */
	SProcSimpleReq,		   /* GetPointerControl, */
	SProcSetScreenSaver,
	SProcSimpleReq, /* GetScreenSaver, */
	SProcChangeHosts,
	SProcSimpleReq,	  /* 110 ListHosts, */
	SProcSimpleReq,	  /* SProcChangeAccessControl, */
	SProcSimpleReq,	  /* SProcChangeCloseDownMode, */
	SProcResourceReq, /* SProcKillClient, */
	SProcRotateProperties,
	SProcSimpleReq, /* 115 ForceScreenSaver */
	SProcSimpleReq, /* SetPointerMapping, */
	SProcSimpleReq, /* GetPointerMapping, */
	SProcSimpleReq, /* SetModifierMapping, */
	SProcSimpleReq, /* GetModifierMapping, */
	0,		/* 120 */
	0,
	0,
	0,
	0,
	0, /* 125 */
	0,
	SProcNoOperation};

void (*EventSwapVector[128])(xEvent*, xEvent*) =
    {
	(void (*)(xEvent*, xEvent*))SErrorEvent,
	(void (*)(xEvent*, xEvent*))NotImplemented,
	(void (*)(xEvent*, xEvent*))SKeyButtonPtrEvent,
	(void (*)(xEvent*, xEvent*))SKeyButtonPtrEvent,
	(void (*)(xEvent*, xEvent*))SKeyButtonPtrEvent,
	(void (*)(xEvent*, xEvent*))SKeyButtonPtrEvent, /* 5 */
	(void (*)(xEvent*, xEvent*))SKeyButtonPtrEvent,
	(void (*)(xEvent*, xEvent*))SEnterLeaveEvent,
	(void (*)(xEvent*, xEvent*))SEnterLeaveEvent,
	(void (*)(xEvent*, xEvent*))SFocusEvent,
	(void (*)(xEvent*, xEvent*))SFocusEvent, /* 10 */
	(void (*)(xEvent*, xEvent*))SKeymapNotifyEvent,
	(void (*)(xEvent*, xEvent*))SExposeEvent,
	(void (*)(xEvent*, xEvent*))SGraphicsExposureEvent,
	(void (*)(xEvent*, xEvent*))SNoExposureEvent,
	(void (*)(xEvent*, xEvent*))SVisibilityEvent, /* 15 */
	(void (*)(xEvent*, xEvent*))SCreateNotifyEvent,
	(void (*)(xEvent*, xEvent*))SDestroyNotifyEvent,
	(void (*)(xEvent*, xEvent*))SUnmapNotifyEvent,
	(void (*)(xEvent*, xEvent*))SMapNotifyEvent,
	(void (*)(xEvent*, xEvent*))SMapRequestEvent, /* 20 */
	(void (*)(xEvent*, xEvent*))SReparentEvent,
	(void (*)(xEvent*, xEvent*))SConfigureNotifyEvent,
	(void (*)(xEvent*, xEvent*))SConfigureRequestEvent,
	(void (*)(xEvent*, xEvent*))SGravityEvent,
	(void (*)(xEvent*, xEvent*))SResizeRequestEvent, /* 25 */
	(void (*)(xEvent*, xEvent*))SCirculateEvent,
	(void (*)(xEvent*, xEvent*))SCirculateEvent,
	(void (*)(xEvent*, xEvent*))SPropertyEvent,
	(void (*)(xEvent*, xEvent*))SSelectionClearEvent,
	(void (*)(xEvent*, xEvent*))SSelectionRequestEvent, /* 30 */
	(void (*)(xEvent*, xEvent*))SSelectionNotifyEvent,
	(void (*)(xEvent*, xEvent*))SColormapEvent,
	(void (*)(xEvent*, xEvent*))SClientMessageEvent,
	(void (*)(xEvent*, xEvent*))SMappingEvent,
};

void (*ReplySwapVector[256])(ClientPtr, int, pointer) =
    {
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetWindowAttributesReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 5 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 10 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetGeometryReply,
	(void (*)(ClientPtr, int, pointer))SQueryTreeReply, /* 15 */
	(void (*)(ClientPtr, int, pointer))SInternAtomReply,
	(void (*)(ClientPtr, int, pointer))SGetAtomNameReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetPropertyReply, /* 20 */
	(void (*)(ClientPtr, int, pointer))SListPropertiesReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetSelectionOwnerReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 25 */
	(void (*)(ClientPtr, int, pointer))SGenericReply,  /* SGrabPointerReply, */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 30 */
	(void (*)(ClientPtr, int, pointer))SGenericReply,  /* SGrabKeyboardReply, */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 35 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SQueryPointerReply,
	(void (*)(ClientPtr, int, pointer))SGetMotionEventsReply,
	(void (*)(ClientPtr, int, pointer))STranslateCoordsReply, /* 40 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetInputFocusReply,
	(void (*)(ClientPtr, int, pointer))SQueryKeymapReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 45 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SQueryFontReply,
	(void (*)(ClientPtr, int, pointer))SQueryTextExtentsReply,
	(void (*)(ClientPtr, int, pointer))SListFontsReply,
	(void (*)(ClientPtr, int, pointer))SListFontsWithInfoReply, /* 50 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetFontPathReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 55 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 60 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 65 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 70 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetImageReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 75 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 80 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SListInstalledColormapsReply,
	(void (*)(ClientPtr, int, pointer))SAllocColorReply,
	(void (*)(ClientPtr, int, pointer))SAllocNamedColorReply, /* 85 */
	(void (*)(ClientPtr, int, pointer))SAllocColorCellsReply,
	(void (*)(ClientPtr, int, pointer))SAllocColorPlanesReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 90 */
	(void (*)(ClientPtr, int, pointer))SQueryColorsReply,
	(void (*)(ClientPtr, int, pointer))SLookupColorReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 95 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SQueryBestSizeReply,
	(void (*)(ClientPtr, int, pointer))SGenericReply, /* SQueryExtensionReply, */
	(void (*)(ClientPtr, int, pointer))SListExtensionsReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 100 */
	(void (*)(ClientPtr, int, pointer))SGetKeyboardMappingReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetKeyboardControlReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 105 */
	(void (*)(ClientPtr, int, pointer))SGetPointerControlReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SGetScreenSaverReply,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))SListHostsReply, /* 110 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented,
	(void (*)(ClientPtr, int, pointer))NotImplemented, /* 115 */
	(void (*)(ClientPtr, int, pointer))SGenericReply,  /* SetPointerMapping */
	(void (*)(ClientPtr, int, pointer))SGetPointerMappingReply,
	(void (*)(ClientPtr, int, pointer))SGenericReply,	     /* SetModifierMapping */
	(void (*)(ClientPtr, int, pointer))SGetModifierMappingReply, /* 119 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* 120 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* 121 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* 122 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* 123 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* 124 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* 125 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* 126 */
	(void (*)(ClientPtr, int, pointer))NotImplemented,	     /* NoOperation */
	(void (*)(ClientPtr, int, pointer))NotImplemented};
