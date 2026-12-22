/* $XConsortium: XTest.h,v 1.4 92/04/20 13:13:54 rws Exp $ */
/*

Copyright 1992 by the Massachusetts Institute of Technology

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

#ifndef _XTEST_H_
#define _XTEST_H_

#define X_XTestGetVersion	0
#define X_XTestCompareCursor	1
#define X_XTestFakeInput	2

#define XTestNumberEvents	0

#define XTestNumberErrors	0

#define XTestMajorVersion	2
#define XTestMinorVersion	1

#define XTestExtensionName	"XTEST"

#ifndef _XTEST_SERVER_

Bool XTestQueryExtension(
    Display*		/* dpy */,
    int*		/* event_basep */,
    int*		/* error_basep */,
    int*		/* majorp */,
    int*		/* minorp */
);

Bool XTestCompareCursorWithWindow(
    Display*		/* dpy */,
    Window		/* window */,
    Cursor		/* cursor */
);

Bool XTestCompareCurrentCursorWithWindow(
    Display*		/* dpy */,
    Window		/* window */
);

extern int XTestFakeKeyEvent(
    Display*		/* dpy */,
    unsigned int	/* keycode */,
    Bool		/* is_press */,
    unsigned long	/* delay */
);

extern int XTestFakeButtonEvent(
    Display*		/* dpy */,
    unsigned int	/* button */,
    Bool		/* is_press */,
    unsigned long	/* delay */
);

extern int XTestFakeMotionEvent(
    Display*		/* dpy */,
    int			/* screen */,
    int			/* x */,
    int			/* y */,
    unsigned long	/* delay */
);

extern int XTestFakeRelativeMotionEvent(
    Display*		/* dpy */,
    int			/* x */,
    int			/* y */,
    unsigned long	/* delay */
);

void XTestSetGContextOfGC(
    GC			/* gc */,
    GContext		/* gid */
);

void XTestSetVisualIDOfVisual(
    Visual*		/* visual */,
    VisualID		/* visualid */
);

Status XTestDiscard(
    Display*		/* dpy */
);

#endif /* _XTEST_SERVER_ */

#endif
