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
/* $XConsortium: dix.h,v 1.60 91/10/30 14:49:57 rws Exp $ */

#ifndef DIX_H
#define DIX_H
#include "X.h"

#include <sys/time.h>
#include "gc.h"
#include "window.h"
#include "screenint.h"
#ifndef SCREENINTSTRUCT_H
typedef struct _ScreenInfo ScreenInfo;
#endif

#define EARLIER	 -1
#define SAMETIME 0
#define LATER	 1

#define NullClient ((ClientPtr)0)
#define REQUEST(type) \
	type* stuff = (type*)client->requestBuffer

#define REQUEST_SIZE_MATCH(req) \
	if((sizeof(req) >> 2) != stuff->length) \
	return (BadLength)

#define REQUEST_AT_LEAST_SIZE(req) \
	if((sizeof(req) >> 2) > stuff->length) \
	return (BadLength)

#define REQUEST_FIXED_SIZE(req, n) \
	if(((sizeof(req) >> 2) > stuff->length) || \
	   (((sizeof(req) + (n) + 3) >> 2) != stuff->length)) \
	return (BadLength)

#define LEGAL_NEW_RESOURCE(id, client) \
	if(!LegalNewID(id, client)) { \
		client->errorValue = id; \
		return (BadIDChoice); \
	}

#define LOOKUP_DRAWABLE(did, client) \
	((client->lastDrawableID == did) ? client->lastDrawable : (DrawablePtr)LookupDrawable(did, client))

#define VERIFY_GC(pGC, rid, client) \
	if(client->lastGCID == rid) \
		pGC = client->lastGC; \
	else \
		pGC = (GC*)LookupIDByType(rid, RT_GC); \
	if(!pGC) { \
		client->errorValue = rid; \
		return (BadGC); \
	}

#define VALIDATE_DRAWABLE_AND_GC(drawID, pDraw, pGC, client) \
	if((stuff->gc == INVALID) || (client->lastGCID != stuff->gc) || \
	   (client->lastDrawableID != drawID)) { \
		if(client->lastDrawableID != drawID) { \
			pDraw = (DrawablePtr)LookupIDByClass(drawID, RC_DRAWABLE); \
			if(!pDraw) { \
				client->errorValue = drawID; \
				return (BadDrawable); \
			} \
		} else \
			pDraw = client->lastDrawable; \
		VERIFY_GC(pGC, stuff->gc, client); \
		if((pDraw->type == UNDRAWABLE_WINDOW) || \
		   (pGC->depth != pDraw->depth) || \
		   (pGC->pScreen != pDraw->pScreen)) \
			return (BadMatch); \
		client->lastDrawable   = pDraw; \
		client->lastDrawableID = drawID; \
		client->lastGC	       = pGC; \
		client->lastGCID       = stuff->gc; \
	} else { \
		pGC   = client->lastGC; \
		pDraw = client->lastDrawable; \
	} \
	if(pGC->serialNumber != pDraw->serialNumber) \
		ValidateGC(pDraw, pGC);

#define WriteReplyToClient(pClient, size, pReply) \
	if((pClient)->swapped) \
		(*ReplySwapVector[((xReq*)(pClient)->requestBuffer)->reqType])(pClient, (int)(size), (pointer)(pReply)); \
	else \
		(void)WriteToClient(pClient, (int)(size), (char*)(pReply));

#define WriteSwappedDataToClient(pClient, size, pbuf) \
	if((pClient)->swapped) \
		(*(pClient)->pSwapReplyFunc)(pClient, (int)(size), (pointer)(pbuf)); \
	else \
		(void)WriteToClient(pClient, (int)(size), (char*)(pbuf));

typedef struct _TimeStamp* TimeStampPtr;

typedef struct _WorkQueue* WorkQueuePtr;

extern ClientPtr  requestingClient;
extern ClientPtr* clients;
extern ClientPtr  serverClient;
extern int	  currentMaxClients;
extern long*	  checkForInput[2];

#define NEED_EVENTS
#define NEED_REPLIES
#include "Xproto.h"

extern int (*InitialVector[3])(ClientPtr);
extern int (*ProcVector[256])(ClientPtr);
extern int (*SwappedProcVector[256])(ClientPtr);
struct _xEvent;
extern void (*EventSwapVector[128])(struct _xEvent*, struct _xEvent*);
extern void (*ReplySwapVector[256])(ClientPtr, int, pointer);

/* atom.c */
extern Atom  MakeAtom(char* string, unsigned len, Bool makeit);
extern int   ValidAtom(Atom atom);
extern char* NameForAtom(Atom atom);
extern void  AtomError(void);
extern void  InitAtoms(void);
extern void  FreeAllAtoms(void);
/* dispatch.c */
extern void	 SetInputCheck(long* c0, long* c1);
extern void	 UpdateCurrentTime(void);
extern void	 UpdateCurrentTimeIf(void);
extern void	 InitSelections(void);
extern void	 FlushClientCaches(XID id);
extern void	 Dispatch(void);
extern void	 CloseDownClient(ClientPtr client);
extern void	 SendErrorToClient(ClientPtr client, unsigned majorCode, unsigned short minorCode, XID resId, int errorCode);
extern int	 ProcBadRequest(ClientPtr client);
extern int	 ProcCreateWindow(ClientPtr client);
extern int	 ProcChangeWindowAttributes(ClientPtr client);
extern int	 ProcGetWindowAttributes(ClientPtr client);
extern int	 ProcDestroyWindow(ClientPtr client);
extern int	 ProcDestroySubwindows(ClientPtr client);
extern int	 ProcChangeSaveSet(ClientPtr client);
extern int	 ProcReparentWindow(ClientPtr client);
extern int	 ProcMapWindow(ClientPtr client);
extern int	 ProcMapSubwindows(ClientPtr client);
extern int	 ProcUnmapWindow(ClientPtr client);
extern int	 ProcUnmapSubwindows(ClientPtr client);
extern int	 ProcConfigureWindow(ClientPtr client);
extern int	 ProcCirculateWindow(ClientPtr client);
extern int	 ProcGetGeometry(ClientPtr client);
extern int	 ProcQueryTree(ClientPtr client);
extern int	 ProcInternAtom(ClientPtr client);
extern int	 ProcGetAtomName(ClientPtr client);
extern int	 ProcDeleteProperty(ClientPtr client);
extern int	 ProcSetSelectionOwner(ClientPtr client);
extern int	 ProcGetSelectionOwner(ClientPtr client);
extern int	 ProcConvertSelection(ClientPtr client);
extern int	 ProcGrabServer(ClientPtr client);
extern int	 ProcUngrabServer(ClientPtr client);
extern int	 ProcTranslateCoords(ClientPtr client);
extern int	 ProcOpenFont(ClientPtr client);
extern int	 ProcCloseFont(ClientPtr client);
extern int	 ProcQueryFont(ClientPtr client);
extern int	 ProcQueryTextExtents(ClientPtr client);
extern int	 ProcListFonts(ClientPtr client);
extern int	 ProcListFontsWithInfo(ClientPtr client);
extern void	 dixDestroyPixmap(PixmapPtr pPixmap, Pixmap pid);
extern int	 ProcCreatePixmap(ClientPtr client);
extern int	 ProcFreePixmap(ClientPtr client);
extern int	 ProcCreateGC(ClientPtr client);
extern int	 ProcChangeGC(ClientPtr client);
extern int	 ProcCopyGC(ClientPtr client);
extern int	 ProcSetDashes(ClientPtr client);
extern int	 ProcSetClipRectangles(ClientPtr client);
extern int	 ProcFreeGC(ClientPtr client);
extern int	 ProcClearToBackground(ClientPtr client);
extern int	 ProcCopyArea(ClientPtr client);
extern int	 ProcCopyPlane(ClientPtr client);
extern int	 ProcPolyPoint(ClientPtr client);
extern int	 ProcPolyLine(ClientPtr client);
extern int	 ProcPolySegment(ClientPtr client);
extern int	 ProcPolyRectangle(ClientPtr client);
extern int	 ProcPolyArc(ClientPtr client);
extern int	 ProcFillPoly(ClientPtr client);
extern int	 ProcPolyFillRectangle(ClientPtr client);
extern int	 ProcPolyFillArc(ClientPtr client);
extern int	 ProcPutImage(ClientPtr client);
extern int	 ProcGetImage(ClientPtr client);
extern int	 ProcPolyText(ClientPtr client);
extern int	 ProcImageText8(ClientPtr client);
extern int	 ProcImageText16(ClientPtr client);
extern int	 ProcCreateColormap(ClientPtr client);
extern int	 ProcFreeColormap(ClientPtr client);
extern int	 ProcCopyColormapAndFree(ClientPtr client);
extern int	 ProcInstallColormap(ClientPtr client);
extern int	 ProcUninstallColormap(ClientPtr client);
extern int	 ProcListInstalledColormaps(ClientPtr client);
extern int	 ProcAllocColor(ClientPtr client);
extern int	 ProcAllocNamedColor(ClientPtr client);
extern int	 ProcAllocColorCells(ClientPtr client);
extern int	 ProcAllocColorPlanes(ClientPtr client);
extern int	 ProcFreeColors(ClientPtr client);
extern int	 ProcStoreColors(ClientPtr client);
extern int	 ProcStoreNamedColor(ClientPtr client);
extern int	 ProcQueryColors(ClientPtr client);
extern int	 ProcLookupColor(ClientPtr client);
extern int	 ProcCreateCursor(ClientPtr client);
extern int	 ProcCreateGlyphCursor(ClientPtr client);
extern int	 ProcFreeCursor(ClientPtr client);
extern int	 ProcQueryBestSize(ClientPtr client);
extern int	 ProcSetScreenSaver(ClientPtr client);
extern int	 ProcGetScreenSaver(ClientPtr client);
extern int	 ProcChangeHosts(ClientPtr client);
extern int	 ProcListHosts(ClientPtr client);
extern int	 ProcChangeAccessControl(ClientPtr client);
extern int	 ProcKillClient(ClientPtr client);
extern void	 CloseDownRetainedResources(void);
extern int	 ProcSetFontPath(ClientPtr client);
extern int	 ProcGetFontPath(ClientPtr client);
extern int	 ProcChangeCloseDownMode(ClientPtr client);
extern int	 ProcForceScreenSaver(ClientPtr client);
extern int	 ProcNoOperation(ClientPtr client);
extern void	 InitProcVectors(void);
extern ClientPtr NextAvailableClient(pointer ospriv);
extern int	 ProcInitialConnection(ClientPtr client);
extern int	 ProcEstablishConnection(ClientPtr client);
extern void	 DeleteWindowFromAnySelections(WindowPtr pWin);
extern void	 MarkClientException(ClientPtr client);
/* dixutils.c */
extern int	 CompareTimeStamps(TimeStamp a, TimeStamp b);
extern TimeStamp ClientTimeToServerTime(CARD32 c);
extern void	 CopyISOLatin1Lowered(unsigned char* dest, unsigned char* source, int length);
extern WindowPtr LookupWindow(XID rid, ClientPtr client);
extern pointer	 LookupDrawable(XID rid, ClientPtr client);
extern int	 AlterSaveSetForClient(ClientPtr client, WindowPtr pWin, unsigned mode);
extern void	 DeleteWindowFromAnySaveSet(WindowPtr pWin);
extern void	 NoopDDA(void);
extern void	 BlockHandler(pointer pTimeout, pointer pReadmask);
extern void	 WakeupHandler(unsigned long result, pointer pReadmask);
extern Bool	 RegisterBlockAndWakeupHandlers(void (*blockHandler)(pointer, struct timeval**, pointer), void (*wakeupHandler)(pointer, int, pointer), pointer blockData);
extern void	 RemoveBlockAndWakeupHandlers(void (*blockHandler)(pointer, struct timeval**, pointer), void (*wakeupHandler)(pointer, int, pointer), pointer blockData);
extern void	 InitBlockAndWakeupHandlers(void);
extern void	 ProcessWorkQueue(void);
extern Bool	 QueueWorkProc(Bool (*function)(ClientPtr, pointer), ClientPtr client, pointer closure);
extern Bool	 ClientSleep(ClientPtr client, Bool (*function)(ClientPtr, pointer), pointer closure);
extern Bool	 ClientSignal(ClientPtr client);
extern void	 ClientWakeup(ClientPtr client);
extern Bool	 ClientIsAsleep(ClientPtr client);
/* initatoms.c */
extern void MakePredeclaredAtoms(void);
extern void InitOutput(ScreenInfo* pScreenInfo, int argc, char** argv);
extern void InitInput(int argc, char** argv);

/* main.c */
extern void NotImplemented(void);
extern int  AllocateScreenPrivateIndex(void);
extern int  AddScreen(Bool (*pfnInit)(int, ScreenPtr, int, char**), int argc, char** argv);
/* swapreq.c */
extern int  SProcSimpleReq(ClientPtr client);
extern int  SProcResourceReq(ClientPtr client);
extern int  SProcCreateWindow(ClientPtr client);
extern int  SProcChangeWindowAttributes(ClientPtr client);
extern int  SProcReparentWindow(ClientPtr client);
extern int  SProcConfigureWindow(ClientPtr client);
extern int  SProcInternAtom(ClientPtr client);
extern int  SProcChangeProperty(ClientPtr client);
extern int  SProcDeleteProperty(ClientPtr client);
extern int  SProcGetProperty(ClientPtr client);
extern int  SProcSetSelectionOwner(ClientPtr client);
extern int  SProcConvertSelection(ClientPtr client);
extern int  SProcSendEvent(ClientPtr client);
extern int  SProcGrabPointer(ClientPtr client);
extern int  SProcGrabButton(ClientPtr client);
extern int  SProcUngrabButton(ClientPtr client);
extern int  SProcChangeActivePointerGrab(ClientPtr client);
extern int  SProcGrabKeyboard(ClientPtr client);
extern int  SProcGrabKey(ClientPtr client);
extern int  SProcUngrabKey(ClientPtr client);
extern int  SProcGetMotionEvents(ClientPtr client);
extern int  SProcTranslateCoords(ClientPtr client);
extern int  SProcWarpPointer(ClientPtr client);
extern int  SProcSetInputFocus(ClientPtr client);
extern int  SProcOpenFont(ClientPtr client);
extern int  SProcListFonts(ClientPtr client);
extern int  SProcListFontsWithInfo(ClientPtr client);
extern int  SProcSetFontPath(ClientPtr client);
extern int  SProcCreatePixmap(ClientPtr client);
extern int  SProcCreateGC(ClientPtr client);
extern int  SProcChangeGC(ClientPtr client);
extern int  SProcCopyGC(ClientPtr client);
extern int  SProcSetDashes(ClientPtr client);
extern int  SProcSetClipRectangles(ClientPtr client);
extern int  SProcClearToBackground(ClientPtr client);
extern int  SProcCopyArea(ClientPtr client);
extern int  SProcCopyPlane(ClientPtr client);
extern int  SProcPoly(ClientPtr client);
extern int  SProcFillPoly(ClientPtr client);
extern int  SProcPutImage(ClientPtr client);
extern int  SProcGetImage(ClientPtr client);
extern int  SProcPolyText(ClientPtr client);
extern int  SProcImageText(ClientPtr client);
extern int  SProcCreateColormap(ClientPtr client);
extern int  SProcCopyColormapAndFree(ClientPtr client);
extern int  SProcAllocColor(ClientPtr client);
extern int  SProcAllocNamedColor(ClientPtr client);
extern int  SProcAllocColorCells(ClientPtr client);
extern int  SProcAllocColorPlanes(ClientPtr client);
extern int  SProcFreeColors(ClientPtr client);
extern int  SProcStoreColors(ClientPtr client);
extern void SwapColorItem(xColorItem* pItem);
extern int  SProcStoreNamedColor(ClientPtr client);
extern int  SProcQueryColors(ClientPtr client);
extern int  SProcLookupColor(ClientPtr client);
extern int  SProcCreateCursor(ClientPtr client);
extern int  SProcCreateGlyphCursor(ClientPtr client);
extern int  SProcRecolorCursor(ClientPtr client);
extern int  SProcQueryBestSize(ClientPtr client);
extern int  SProcQueryExtension(ClientPtr client);
extern int  SProcChangeKeyboardMapping(ClientPtr client);
extern int  SProcChangeKeyboardControl(ClientPtr client);
extern int  SProcChangePointerControl(ClientPtr client);
extern int  SProcSetScreenSaver(ClientPtr client);
extern int  SProcChangeHosts(ClientPtr client);
extern int  SProcRotateProperties(ClientPtr client);
extern int  SProcNoOperation(ClientPtr client);
extern void SwapTimecoord(xTimecoord* pCoord);
extern void SwapRGB(xrgb* prgb);
extern void SwapConnClientPrefix(xConnClientPrefix* pCCP);

#endif /* DIX_H */
