/*
* $XConsortium: TextSinkP.h,v 1.4 90/04/30 17:46:39 converse Exp $
*/


/***********************************************************
Copyright 1987, 1988 by Digital Equipment Corporation, Maynard, Massachusetts,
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

/* 
 * TextSinkP.h - Private definitions for TextSink object
 * 
 */

#ifndef _XawTextSinkP_h
#define _XawTextSinkP_h

/***********************************************************************
 *
 * TextSink Object Private Data
 *
 ***********************************************************************/

#include <X11/ObjectP.h>
#include <X11/Xaw/TextP.h>	/* This source works with the Text widget. */
#include <X11/Xaw/TextSrcP.h>	/* This source works with the Text Source. */
#include <X11/Xaw/TextSink.h>

/************************************************************
 *
 * New fields for the TextSink object class record.
 *
 ************************************************************/

typedef struct _TextSinkClassPart {
  void (*DisplayText)(Widget, Position, Position, XawTextPosition,
		      XawTextPosition, Boolean);
  void (*InsertCursor)(Widget, Position, Position, XawTextInsertState);
  void (*ClearToBackground)(Widget, Position, Position, Dimension,
			    Dimension);
  void (*FindPosition)(Widget, XawTextPosition, int, int, Boolean,
		       XawTextPosition*, int*, int*);
  void (*FindDistance)(Widget, XawTextPosition, int, XawTextPosition,
		       int*, XawTextPosition*, int*);
  void (*Resolve)(Widget, XawTextPosition, int, int, XawTextPosition*);
  int  (*MaxLines)(Widget, Dimension);
  int  (*MaxHeight)(Widget, int);
  void (*SetTabs)(Widget, int, short*);
  void (*GetCursorBounds)(Widget, XRectangle*);
} TextSinkClassPart;

/* Full class record declaration */
typedef struct _TextSinkClassRec {
    ObjectClassPart     object_class;
    TextSinkClassPart	text_sink_class;
} TextSinkClassRec;

extern TextSinkClassRec textSinkClassRec;

/* New fields for the TextSink object record */
typedef struct {
    /* resources */
    XFontStruct	*font;		/* Font to draw in. */
    Pixel foreground;		/* Foreground color. */
    Pixel background;		/* Background color. */

    /* private state. */
    Position *tabs;		/* The tab stops as pixel values. */
    short    *char_tabs;	/* The tabs stops as character values. */
    int      tab_count;		/* number of items in tabs */

} TextSinkPart;

/****************************************************************
 *
 * Full instance record declaration
 *
 ****************************************************************/

typedef struct _TextSinkRec {
  ObjectPart    object;
  TextSinkPart	text_sink;
} TextSinkRec;

/************************************************************
 *
 * Private declarations.
 *
 ************************************************************/

#define XtInheritDisplayText \
    ((void (*)(Widget, Position, Position, XawTextPosition, \
	       XawTextPosition, Boolean)) _XtInherit)
#define XtInheritInsertCursor \
    ((void (*)(Widget, Position, Position, XawTextInsertState)) _XtInherit)
#define XtInheritClearToBackground \
    ((void (*)(Widget, Position, Position, Dimension, Dimension)) _XtInherit)
#define XtInheritFindPosition \
    ((void (*)(Widget, XawTextPosition, int, int, Boolean, \
	       XawTextPosition*, int*, int*)) _XtInherit)
#define XtInheritFindDistance \
    ((void (*)(Widget, XawTextPosition, int, XawTextPosition, \
	       int*, XawTextPosition*, int*)) _XtInherit)
#define XtInheritResolve \
    ((void (*)(Widget, XawTextPosition, int, int, XawTextPosition*)) \
     _XtInherit)
#define XtInheritMaxLines \
    ((int (*)(Widget, Dimension)) _XtInherit)
#define XtInheritMaxHeight \
    ((int (*)(Widget, int)) _XtInherit)
#define XtInheritSetTabs \
    ((void (*)(Widget, int, short*)) _XtInherit)
#define XtInheritGetCursorBounds \
    ((void (*)(Widget, XRectangle*)) _XtInherit)

#endif /* _XawTextSinkP_h */
