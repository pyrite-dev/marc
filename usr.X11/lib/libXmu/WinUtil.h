/* $XConsortium: WinUtil.h,v 1.6 91/07/22 23:46:21 converse Exp $
 *
 * Copyright 1988 by the Massachusetts Institute of Technology
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted, provided 
 * that the above copyright notice appear in all copies and that both that 
 * copyright notice and this permission notice appear in supporting 
 * documentation, and that the name of M.I.T. not be used in advertising
 * or publicity pertaining to distribution of the software without specific, 
 * written prior permission. M.I.T. makes no representations about the 
 * suitability of this software for any purpose.  It is provided "as is"
 * without express or implied warranty.
 *
 * The X Window System is a Trademark of MIT.
 *
 * The interfaces described by this header file are for miscellaneous utilities
 * and are not part of the Xlib standard.
 */

#ifndef _XMU_WINDOWUTIL_H_
#define _XMU_WINDOWUTIL_H_

#include <X11/Xutil.h>

extern Window XmuClientWindow(
    Display*	/* dpy */,
    Window 	/* win */
);

extern Bool XmuUpdateMapHints(
    Display*	/* dpy */,
    Window	/* win */,
    XSizeHints*	/* hints */
);

extern Screen *XmuScreenOfWindow(
    Display*	/* dpy */,
    Window 	/* w */
);


#endif /* _XMU_WINDOWUTIL_H_ */
