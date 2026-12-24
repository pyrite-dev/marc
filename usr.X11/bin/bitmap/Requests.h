/*
 * $XConsortium: Requests.h,v 1.5 90/12/08 17:29:57 dmatic Exp $
 *
 * Copyright 1989 Massachusetts Institute of Technology
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of M.I.T. not be used in advertising or
 * publicity pertaining to distribution of the software without specific,
 * written prior permission.  M.I.T. makes no representations about the
 * suitability of this software for any purpose.  It is provided "as is"
 * without express or implied warranty.
 *
 * M.I.T. DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING ALL
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL M.I.T.
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION
 * OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 * CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * Author:  Davor Matic, MIT X Consortium
 */

#ifndef _Requests_h
#define _Requests_h

/* One-point and two-point draw functions share BWStatus.draw. */
typedef void (*BWOnePointProc)(Widget, Position, Position, int);
typedef void (*BWTwoPointProc)(Widget, Position, Position, Position, Position, int);
typedef void (*BWTwoPointTimedProc)(Widget, Position, Position, Position, Position, Time);

typedef struct {
	Boolean	 success;
	Position at_x, at_y;
	Position from_x, from_y,
	    to_x, to_y;
	union {
		BWOnePointProc one;
		BWTwoPointProc two;
	} draw;
	int	     value;
	Time	     btime;
	unsigned int state;
} BWStatus;

void OnePointEngage(Widget w, BWStatus* status, BWOnePointProc draw, unsigned int* state);
void OnePointTerminate(Widget w, BWStatus* status, BWOnePointProc draw);
void OnePointTerminateTransparent(Widget w, BWStatus* status, BWOnePointProc draw);
void DragOnePointEngage(Widget w, BWStatus* status, BWOnePointProc draw, unsigned int* state);
void DragOnePointTerminate(Widget w, BWStatus* status, XPointer client_data);
void TwoPointsEngage(Widget w, BWStatus* status, BWTwoPointProc draw, unsigned int* state);
void TwoPointsTerminate(Widget w, BWStatus* status, BWTwoPointProc draw);
void TwoPointsTerminateTransparent(Widget w, BWStatus* status, BWTwoPointProc draw);
void TwoPointsTerminateTimed(Widget w, BWStatus* status, BWTwoPointTimedProc draw);
void DragTwoPointsEngage(Widget w, BWStatus* status, BWTwoPointProc draw, unsigned int* state);
void DragTwoPointsTerminate(Widget w, BWStatus* status, BWTwoPointProc draw);
void Interface(Widget w, XPointer status, void (*action)(Widget));
void Paste(Widget w, Position at_x, Position at_y, int value);
void OnePointImmediateEngage(Widget w, BWStatus* status, BWOnePointProc draw, unsigned int* state);
void OnePointHandler(Widget w, XtPointer client_data, XEvent* event, Boolean* cont);
void TwoPointsHandler(Widget w, XtPointer client_data, XEvent* event, Boolean* cont);

#endif /* _Requests_h */
