/* $XConsortium: input.h,v 1.12 92/08/21 15:09:38 rws Exp $ */
/************************************************************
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

********************************************************/
#ifndef INPUT_H
#define INPUT_H
#include "X.h"

#include "misc.h"
#define NEED_EVENTS
#define NEED_REPLIES
#include "Xproto.h"
#include "window.h"
#include "cursor.h"
#include "screenint.h"

#define DEVICE_INIT  0
#define DEVICE_ON    1
#define DEVICE_OFF   2
#define DEVICE_CLOSE 3

#define MAP_LENGTH     256
#define DOWN_LENGTH    32 /* 256/8 => number of bytes to hold 256 bits */
#define NullGrab       ((GrabPtr)NULL)
#define PointerRootWin ((WindowPtr)PointerRoot)
#define NoneWin	       ((WindowPtr)None)
#define NullDevice     ((DevicePtr)NULL)

#ifndef FollowKeyboard
#define FollowKeyboard 3
#endif
#ifndef FollowKeyboardWin
#define FollowKeyboardWin ((WindowPtr)FollowKeyboard)
#endif
#ifndef RevertToFollowKeyboard
#define RevertToFollowKeyboard 3
#endif

typedef unsigned long	      Leds;
typedef struct _OtherClients* OtherClientsPtr;
typedef struct _InputClients* InputClientsPtr;
typedef struct _GrabRec*      GrabPtr;
typedef struct _DeviceIntRec* DeviceIntPtr;

typedef struct _DetailRec { /* Grab details may be bit masks */
	unsigned short exact;
	Mask*	       pMask;
} DetailRec;

typedef int (*DeviceProc)(DeviceIntPtr, int);
typedef void (*ProcessInputProc)(xEvent*, DeviceIntPtr, int);

typedef struct _DeviceRec {
	pointer		 devicePrivate;
	ProcessInputProc processInputProc; /* current */
	ProcessInputProc realInputProc;	   /* deliver */
	ProcessInputProc enqueueInputProc; /* enqueue */
	Bool		 on;		   /* used by DDX to keep state */
} DeviceRec, *DevicePtr;

typedef struct {
	int	      click, bell, bell_pitch, bell_duration;
	Bool	      autoRepeat;
	unsigned char autoRepeats[32];
	Leds	      leds;
	unsigned char id;
} KeybdCtrl;

typedef struct {
	KeySym* map;
	KeyCode minKeyCode,
	    maxKeyCode;
	int mapWidth;
} KeySymsRec, *KeySymsPtr;

typedef struct {
	int	      num, den, threshold;
	unsigned char id;
} PtrCtrl;

typedef struct {
	int	      resolution, min_value, max_value;
	int	      integer_displayed;
	unsigned char id;
} IntegerCtrl;

typedef struct {
	int	      max_symbols, num_symbols_supported;
	int	      num_symbols_displayed;
	KeySym*	      symbols_supported;
	KeySym*	      symbols_displayed;
	unsigned char id;
} StringCtrl;

typedef struct {
	int	      percent, pitch, duration;
	unsigned char id;
} BellCtrl;

typedef struct {
	Leds	      led_values;
	Mask	      led_mask;
	unsigned char id;
} LedCtrl;

extern KeybdCtrl defaultKeyboardControl;
extern PtrCtrl	 defaultPointerControl;

extern void ProcessInputEvents(void);
extern int  LegalModifier(BYTE key, DevicePtr pDev);

/* devices.c */
extern Bool	 InitStringFeedbackClassDeviceStruct(DeviceIntPtr dev, void (*controlProc)(DeviceIntPtr, StringCtrl*), int max_symbols, int num_symbols_supported, KeySym* symbols);
extern Bool	 InitPointerDeviceStruct(DevicePtr device, CARD8* map, int numButtons, int (*motionProc)(DeviceIntPtr, xTimecoord*, unsigned long, unsigned long, ScreenPtr), void (*controlProc)(DeviceIntPtr, PtrCtrl*), int numMotionEvents);
extern int	 Ones(Mask mask);
extern DevicePtr AddInputDevice(DeviceProc deviceProc, Bool autoStart);
extern Bool	 EnableDevice(DeviceIntPtr dev);
extern Bool	 DisableDevice(DeviceIntPtr dev);
extern int	 InitAndStartDevices(void);
extern void	 CloseDownDevices(void);
extern int	 NumMotionEvents(void);
extern void	 RegisterPointerDevice(DevicePtr device);
extern void	 RegisterKeyboardDevice(DevicePtr device);
extern DevicePtr LookupKeyboardDevice(void);
extern DevicePtr LookupPointerDevice(void);
extern void	 QueryMinMaxKeyCodes(KeyCode* minCode, KeyCode* maxCode);
extern Bool	 SetKeySymsMap(KeySymsPtr dst, KeySymsPtr src);
extern Bool	 InitKeyClassDeviceStruct(DeviceIntPtr dev, KeySymsPtr pKeySyms, CARD8 pModifiers[]);
extern Bool	 InitButtonClassDeviceStruct(DeviceIntPtr dev, int numButtons, CARD8* map);
extern Bool	 InitValuatorClassDeviceStruct(DeviceIntPtr dev, int numAxes, int (*motionProc)(DeviceIntPtr, xTimecoord*, unsigned long, unsigned long, ScreenPtr), int numMotionEvents, int mode);
extern Bool	 InitFocusClassDeviceStruct(DeviceIntPtr dev);
extern Bool	 InitKbdFeedbackClassDeviceStruct(DeviceIntPtr dev, void (*bellProc)(int, DeviceIntPtr), void (*controlProc)(DeviceIntPtr, KeybdCtrl*));
extern Bool	 InitPtrFeedbackClassDeviceStruct(DeviceIntPtr dev, void (*controlProc)(DeviceIntPtr, PtrCtrl*));
extern Bool	 InitBellFeedbackClassDeviceStruct(DeviceIntPtr dev, void (*bellProc)(int, DeviceIntPtr), void (*controlProc)(DeviceIntPtr, BellCtrl*));
extern Bool	 InitLedFeedbackClassDeviceStruct(DeviceIntPtr dev, void (*controlProc)(DeviceIntPtr, LedCtrl*));
extern Bool	 InitIntegerFeedbackClassDeviceStruct(DeviceIntPtr dev, void (*controlProc)(DeviceIntPtr, IntegerCtrl*));
extern Bool	 InitKeyboardDeviceStruct(DevicePtr device, KeySymsPtr pKeySyms, CARD8 pModifiers[], void (*bellProc)(int, DeviceIntPtr), void (*controlProc)(DeviceIntPtr, KeybdCtrl*));
extern int	 SendMappingNotify(CARD8 request, KeyCode firstKeyCode, CARD8 count);
extern Bool	 BadDeviceMap(BYTE* buff, int length, unsigned low, unsigned high, XID* errval);
extern Bool	 AllModifierKeysAreUp(DeviceIntPtr dev, CARD8* map1, int per1, CARD8* map2, int per2);
extern int	 ProcSetModifierMapping(ClientPtr client);
extern int	 ProcGetModifierMapping(ClientPtr client);
extern int	 ProcChangeKeyboardMapping(ClientPtr client);
extern int	 ProcSetPointerMapping(ClientPtr client);
extern int	 ProcGetKeyboardMapping(ClientPtr client);
extern int	 ProcGetPointerMapping(ClientPtr client);
extern void	 NoteLedState(DeviceIntPtr keybd, int led, Bool on);
extern int	 ProcChangeKeyboardControl(ClientPtr client);
extern int	 ProcGetKeyboardControl(ClientPtr client);
extern int	 ProcBell(ClientPtr client);
extern int	 ProcChangePointerControl(ClientPtr client);
extern int	 ProcGetPointerControl(ClientPtr client);
extern void	 MaybeStopHint(DeviceIntPtr dev, ClientPtr client);
extern int	 ProcGetMotionEvents(ClientPtr client);
extern int	 ProcQueryKeymap(ClientPtr client);
/* events.c */
extern int	 GrabDevice(ClientPtr client, DeviceIntPtr dev, unsigned this_mode, unsigned other_mode, Window grabWindow, unsigned ownerEvents, Time ctime, Mask mask, CARD8* status);
extern void	 DeliverFocusedEvent(DeviceIntPtr keybd, xEvent* xE, WindowPtr window, int count);
extern int	 DeliverDeviceEvents(WindowPtr pWin, xEvent* xE, GrabPtr grab, WindowPtr stopAt, DeviceIntPtr dev, int count);
extern void	 DoFocusEvents(DeviceIntPtr dev, WindowPtr fromWin, WindowPtr toWin, int mode);
extern Mask	 EventMaskForClient(WindowPtr pWin, ClientPtr client);
extern void	 WriteEventsToClient(ClientPtr pClient, int count, xEvent* events);
extern Bool	 CheckDeviceGrabs(DeviceIntPtr device, xEvent* xE, int checkFirst, int count);
extern void	 NewCurrentScreen(ScreenPtr newScreen, int x, int y);
extern void	 EnqueueEvent(xEvent* xE, DeviceIntPtr device, int count);
extern Mask	 GetNextEventMask(void);
extern void	 SetMaskForEvent(Mask mask, int event);
extern void	 SetCriticalEvent(int event);
extern Bool	 PointerConfinedToScreen(void);
extern Bool	 IsParent(WindowPtr a, WindowPtr b);
extern WindowPtr GetCurrentRootWindow(void);
extern WindowPtr GetSpriteWindow(void);
extern CursorPtr GetSpriteCursor(void);
extern void	 GetSpritePosition(int* px, int* py);
extern void	 NoticeEventTime(xEvent* xE);
extern void	 ComputeFreezes(void);
extern void	 CheckGrabForSyncs(DeviceIntPtr thisDev, Bool thisMode, Bool otherMode);
extern void	 ActivatePointerGrab(DeviceIntPtr mouse, GrabPtr grab, TimeStamp time, Bool autoGrab);
extern void	 DeactivatePointerGrab(DeviceIntPtr mouse);
extern void	 ActivateKeyboardGrab(DeviceIntPtr keybd, GrabPtr grab, TimeStamp time, Bool passive);
extern void	 DeactivateKeyboardGrab(DeviceIntPtr keybd);
extern void	 AllowSome(ClientPtr client, TimeStamp time, DeviceIntPtr thisDev, int newState);
extern int	 ProcAllowEvents(ClientPtr client);
extern void	 ReleaseActiveGrabs(ClientPtr client);
extern int	 TryClientEvents(ClientPtr client, xEvent* pEvents, int count, Mask mask, Mask filter, GrabPtr grab);
extern int	 DeliverEventsToWindow(WindowPtr pWin, xEvent* pEvents, int count, Mask filter, GrabPtr grab, int mskidx);
extern int	 MaybeDeliverEventsToClient(WindowPtr pWin, xEvent* pEvents, int count, Mask filter, ClientPtr dontClient);
extern int	 DeliverEvents(WindowPtr pWin, xEvent* xE, int count, WindowPtr otherParent);
extern void	 WindowsRestructured(void);
extern void	 DefineInitialRootWindow(WindowPtr win);
extern void	 WindowHasNewCursor(WindowPtr pWin);
extern int	 ProcWarpPointer(ClientPtr client);
extern void	 DeliverGrabbedEvent(xEvent* xE, DeviceIntPtr thisDev, Bool deactivateGrab, int count);
extern void	 ProcessKeyboardEvent(xEvent* xE, DeviceIntPtr keybd, int count);
extern void	 ProcessPointerEvent(xEvent* xE, DeviceIntPtr mouse, int count);
extern void	 RecalculateDeliverableEvents(WindowPtr pWin);
extern int	 OtherClientGone(WindowPtr pWin, XID id);
extern int	 EventSelectForWindow(WindowPtr pWin, ClientPtr client, Mask mask);
extern int	 EventSuppressForWindow(WindowPtr pWin, ClientPtr client, Mask mask, Bool* checkOptional);
extern int	 SetInputFocus(ClientPtr client, DeviceIntPtr dev, Window focusID, CARD8 revertTo, Time ctime, Bool followOK);
extern int	 ProcSetInputFocus(ClientPtr client);
extern int	 ProcGetInputFocus(ClientPtr client);
extern int	 ProcGrabPointer(ClientPtr client);
extern int	 ProcChangeActivePointerGrab(ClientPtr client);
extern int	 ProcUngrabPointer(ClientPtr client);
extern int	 ProcGrabKeyboard(ClientPtr client);
extern int	 ProcUngrabKeyboard(ClientPtr client);
extern int	 ProcQueryPointer(ClientPtr client);
extern void	 InitEvents(void);
extern int	 ProcSendEvent(ClientPtr client);
extern int	 ProcUngrabKey(ClientPtr client);
extern int	 ProcGrabKey(ClientPtr client);
extern int	 ProcGrabButton(ClientPtr client);
extern int	 ProcUngrabButton(ClientPtr client);
extern void	 DeleteWindowFromAnyEvents(WindowPtr pWin, Bool freeResources);
extern void	 CheckCursorConfinement(WindowPtr pWin);
extern int	 ProcRecolorCursor(ClientPtr client);
/* grabs.c */
extern GrabPtr CreateGrab(int client, DeviceIntPtr device, WindowPtr window, Mask eventMask, Bool ownerEvents, Bool keyboardMode, Bool pointerMode, DeviceIntPtr modDevice, unsigned short modifiers, int type, KeyCode keybut, WindowPtr confineTo, CursorPtr cursor);
extern int     DeletePassiveGrab(GrabPtr pGrab, XID id);
extern Bool    GrabMatchesSecond(GrabPtr pFirstGrab, GrabPtr pSecondGrab);
extern int     AddPassiveGrabToList(GrabPtr pGrab);
extern Bool    DeletePassiveGrabFromList(GrabPtr pMinuendGrab);

#endif /* INPUT_H */
