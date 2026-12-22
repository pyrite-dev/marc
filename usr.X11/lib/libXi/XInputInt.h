/* $XConsortium$ */

#ifndef _XINPUTINT_H_
#define _XINPUTINT_H_

#include "extutil.h"

extern XExtDisplayInfo *XInput_find_display(Display *dpy);
extern int CheckExtInit(Display *dpy, int version_index);
extern Status XInputEventToWire(Display *dpy, XEvent *re, xEvent **event,
    int *count);

#endif /* _XINPUTINT_H_ */
