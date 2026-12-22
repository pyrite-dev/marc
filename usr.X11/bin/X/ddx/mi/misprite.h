#ifndef MISPRITE_H
#define MISPRITE_H
/*
 * misprite.h
 *
 * software-sprite/sprite drawing interface spec
 *
 * mi versions of these routines exist.
 */

/* $XConsortium: misprite.h,v 5.3 91/04/26 21:46:02 keith Exp $ */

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
#include "cursor.h"

typedef struct {
	Bool (*RealizeCursor)(ScreenPtr, CursorPtr);
	Bool (*UnrealizeCursor)(ScreenPtr, CursorPtr);
	Bool (*PutUpCursor)(ScreenPtr, CursorPtr, int, int,
			    unsigned long, unsigned long);
	Bool (*SaveUnderCursor)(ScreenPtr, int, int, int, int);
	Bool (*RestoreUnderCursor)(ScreenPtr, int, int, int, int);
	Bool (*MoveCursor)(ScreenPtr, CursorPtr, int, int, int, int,
			   int, int, unsigned long, unsigned long);
	Bool (*ChangeSave)(ScreenPtr, int, int, int, int, int, int);
} miSpriteCursorFuncRec, *miSpriteCursorFuncPtr;

#include "mipointer.h"
extern Bool miSpriteInitialize(ScreenPtr	      pScreen,
			       miSpriteCursorFuncPtr  cursorFuncs,
			       miPointerScreenFuncPtr screenFuncs);
extern Bool miDCInitialize(ScreenPtr		  pScreen,
			   miPointerScreenFuncPtr screenFuncs);

#endif /* MISPRITE_H */
