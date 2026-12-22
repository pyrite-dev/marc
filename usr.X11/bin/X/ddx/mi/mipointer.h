#ifndef MIPOINTER_H
#define MIPOINTER_H
/*
 * mipointer.h
 *
 */

/* $XConsortium: mipointer.h,v 5.4 91/07/19 23:20:09 keith Exp $ */

/*
Copyright 1989 by the Massachusetts Institute of Technology

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose and without fee is hereby granted,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation, and that the name of M.I.T. not be used in
advertising or publicity pertaining to distribution of the software
without specific, written prior permission.  M.I.T. makes no
representations about the suitability of this software for any
purpose.  It is provided "as is" without express or implied warranty.
*/

#include "screenint.h"
#include "input.h"
#include "Xmd.h"
#include "cursor.h"
#include <X11/Xproto.h>

typedef struct {
	Bool (*RealizeCursor)(ScreenPtr, CursorPtr);
	Bool (*UnrealizeCursor)(ScreenPtr, CursorPtr);
	void (*SetCursor)(ScreenPtr, CursorPtr, int, int);
	void (*MoveCursor)(ScreenPtr, int, int);
} miPointerSpriteFuncRec, *miPointerSpriteFuncPtr;

typedef struct {
	Bool (*CursorOffScreen)(ScreenPtr*, int*, int*);
	void (*CrossScreen)(ScreenPtr, Bool);
	void (*WarpCursor)(ScreenPtr, int, int);
	void (*EnqueueEvent)(struct _xEvent*);
	void (*NewEventScreen)(ScreenPtr);
} miPointerScreenFuncRec, *miPointerScreenFuncPtr;

extern Bool miPointerInitialize(ScreenPtr pScreen, miPointerSpriteFuncPtr spriteFuncs, miPointerScreenFuncPtr screenFuncs, Bool waitForUpdate);
extern void miPointerWarpCursor(ScreenPtr pScreen, int x, int y);
extern void miPointerUpdate(void);
extern void miPointerDeltaCursor(int dx, int dy, unsigned long time);
extern void miPointerAbsoluteCursor(int x, int y, unsigned long time);
extern void miPointerPosition(int* x, int* y);
extern void miRegisterPointerDevice(ScreenPtr pScreen, DevicePtr pDevice);
extern int  miPointerGetMotionEvents(DevicePtr pPtr, xTimecoord* coords, unsigned long start, unsigned long stop, ScreenPtr pScreen);
extern int  miPointerGetMotionBufferSize(void);

#endif /* MIPOINTER_H */
