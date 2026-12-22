/*
 * $XConsortium: XIMlibint.h,v 1.13 92/07/29 13:55:45 rws Exp $
 */

/*
 * Copyright 1990, 1991 by OMRON Corporation
 * Copyright 1991 by the Massachusetts Institute of Technology
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the names of OMRON and MIT not be used in
 * advertising or publicity pertaining to distribution of the software without
 * specific, written prior permission.  OMRON and MIT make no representations
 * about the suitability of this software for any purpose.  It is provided
 * "as is" without express or implied warranty.
 *
 * OMRON AND MIT DISCLAIM ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
 * INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO
 * EVENT SHALL OMRON OR MIT BE LIABLE FOR ANY SPECIAL, INDIRECT OR
 * CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE,
 * DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER
 * TORTUOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
 * PERFORMANCE OF THIS SOFTWARE. 
 *
 *	Author:	Seiji Kuwari	OMRON Corporation
 *				kuwa@omron.co.jp
 *				kuwa%omron.co.jp@uunet.uu.net
 */				

#ifndef	_XIMLIBINT_H_
#define	_XIMLIBINT_H_

#include "XIMproto.h"

#define	XIM_INPUTMETHOD		"_XIM_INPUTMETHOD"

#ifndef	ESC
#define	ESC			0x1b
#endif	/* ESC */
#define	ASCII_DESIGNATE		"\033\050\102"

#define hname_size		128
#define offset_of_portnumber	hname_size
#define portnumber_size		2
#define offset_of_version	(offset_of_portnumber + portnumber_size)
#define version_size		4
#define offset_of_minor_version	(offset_of_version + version_size)

#define ipIMofIC(ic) ((XipIM)ic->core.im)
#ifndef	NO_LOCAL_IM
#define ipLocalIMofIC(ic) ((XipLocalIM)ic->core.im)
#endif

extern short _XipTypeOfNextICQueue(XipIC ic);
extern KeySym _XipKeySymOfNextICQueue(XipIC ic);
extern unsigned int _XipStateOfNextICQueue(XipIC ic);
extern char *_XipStringOfNextICQueue(XipIC ic);
extern void _XipFreeNextICQueue(XipIC ic);
extern int _XipPutICQueue(XipIC ic, short type, int length, KeySym keysym, unsigned int state, short string_is_mb, unsigned char *str);
extern void _XipGetNextICQueue(XipIC ic, short *type, int *length, KeySym *keysym, short *string_is_mb, char **ptr);
extern void _XipFreeAllICQueue(XipIC ic);
extern void _XipSaveOverflowICQueue(XipIC ic, short type, int length, KeySym keysym, short string_is_mb, char *ptr);
extern void _XipGetOverflowICQueue(XipIC ic, short *type, int *length, KeySym *keysym, short *string_is_mb, char **ptr);
extern int _XipWriteToIM(XipIM im, char *p, int num);
extern int _XipReadFromIM(XipIM im, char *p, int num);
extern int _XipFlushToIM(XipIM im);
extern Bool _XipConnectIM(XipIM im, Atom im_atom, char *displaybuf);
extern void _XipDisconnectIM(int server);
extern int _XipCallCallbacks(XipIC ic);
extern Bool _XipBackEndFilter(Display *display, Window window, XEvent *ev, XPointer client_data);
extern Status _XipReceiveICValues(XipIC ic, unsigned long mask);
extern int _XipSendICValues(XipIC ic, unsigned long mask);
extern Bool _XipCreateDefIC(XipIM im);
extern char *_XipICSetAttrValues(XipIM im, XIMArg *args, ICAttributes *attr, unsigned long *mask, int offset);
extern char *_XipICSetValues(XipIC ic, XIMArg *args, unsigned long *mask);
extern char *_XipICGetValues(XipIC ic, XIMArg *args, unsigned long *mask, char mask_only);
#ifndef	NO_LOCAL_IM
extern Bool _XipBackEndFilter(Display *display, Window window, XEvent *ev, XPointer client_data);
#endif
#ifdef	XML
extern void _XipChangeLocale(XipIC ic, char *lc_name);
#endif	/* XML */

#endif	/* _XIMLIBINT_H_ */
