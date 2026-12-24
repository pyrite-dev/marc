/*
 * $XConsortium: Handlers.c,v 1.10 91/07/24 15:25:01 converse Exp $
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

#include <X11/StringDefs.h>
#include <X11/IntrinsicP.h>
#include "BitmapP.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

#ifndef abs
#define abs(x) (((int)(x) > 0) ? (x) : -(x))
#endif
#define min(x, y) (((int)(x) < (int)(y)) ? (x) : (y))
#define max(x, y) (((int)(x) > (int)(y)) ? (x) : (y))

#include "Requests.h"

/*****************************************************************************
 *                                  Handlers                                 *
 *****************************************************************************/

#define QueryInSquare(BW, x, y, square_x, square_y) \
	((InBitmapX(BW, x) == (square_x)) && \
	 (InBitmapY(BW, y) == (square_y)))

static void DragOnePointHandler(Widget w, XtPointer client_data, XEvent* event, Boolean* cont) /* ARGSUSED */
{
	BWStatus*    status = (BWStatus*)client_data;
	BitmapWidget BW	    = (BitmapWidget)w;

	(void)cont;
	if(DEBUG)
		fprintf(stderr, "D1PH ");

	switch(event->type) {

	case ButtonPress:
		if(event->xbutton.state != status->state) return;
		if(!QuerySet(status->at_x, status->at_y)) {
			BWStoreToBuffer(w);
			status->value	= Value(BW, event->xbutton.button);
			status->btime	= event->xbutton.time;
			status->at_x	= InBitmapX(BW, event->xbutton.x);
			status->at_y	= InBitmapY(BW, event->xbutton.y);
			status->success = (status->draw.one != NULL);
			if(status->draw.one)
				(*status->draw.one)(w,
						    status->at_x, status->at_y, status->value);
		}
		break;

	case ButtonRelease:
		if(QuerySet(status->at_x, status->at_y)) {
			status->value	= Value(BW, event->xbutton.button);
			status->btime	= event->xbutton.time;
			status->at_x	= InBitmapX(BW, event->xbutton.x);
			status->at_y	= InBitmapY(BW, event->xbutton.y);
			status->success = (status->draw.one != NULL);
			/* SUPPRESS 701 */
			BWTerminateRequest(w, TRUE);
		}
		break;

	case MotionNotify:
		if(QuerySet(status->at_x, status->at_y)) {
			if(!QueryInSquare(BW, event->xmotion.x, event->xmotion.y,
					  status->at_x, status->at_y)) {
				status->at_x = InBitmapX(BW, event->xmotion.x);
				status->at_y = InBitmapY(BW, event->xmotion.y);
				if(status->draw.one)
					(*status->draw.one)(w,
							    status->at_x, status->at_y, status->value);
			}
		}
		break;
	}
}

void DragOnePointEngage(Widget w, BWStatus* status, BWOnePointProc draw, unsigned int* state) {

	status->at_x	 = NotSet;
	status->at_y	 = NotSet;
	status->draw.one = draw;
	status->success	 = False;
	status->state	 = *state;

	XtAddEventHandler(w,
			  ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
			  FALSE, DragOnePointHandler, (XtPointer)status);
}

/* ARGSUSED */
void DragOnePointTerminate(Widget w, BWStatus* status, XPointer client_data) {
	(void)client_data;
	if(status->success) {
		BWChangeNotify(w, NULL, NULL);
		BWSetChanged(w);
	}

	XtRemoveEventHandler(w,
			     ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
			     FALSE, DragOnePointHandler, (XtPointer)status);
}

void OnePointHandler(Widget w, XtPointer client_data, XEvent* event, Boolean* cont) /* ARGSUSED */
{
	BWStatus*    status = (BWStatus*)client_data;
	BitmapWidget BW	    = (BitmapWidget)w;

	(void)cont;
	if(DEBUG)
		fprintf(stderr, "1PH ");

	switch(event->type) {

	case Expose:
		if(QuerySet(status->at_x, status->at_y)) {
			BWClip(w, event->xexpose.x, event->xexpose.y,
			       event->xexpose.width, event->xexpose.height);
			if(status->draw.one)
				(*status->draw.one)(w,
						    status->at_x, status->at_y, Highlight);

			BWUnclip(w);
		}
		break;

	case ButtonPress:
		if(event->xbutton.state != status->state) return;
		if(!QuerySet(status->at_x, status->at_y)) {
			status->value = Value(BW, event->xbutton.button);
			status->btime = event->xbutton.time;
			status->at_x  = InBitmapX(BW, event->xbutton.x);
			status->at_y  = InBitmapY(BW, event->xbutton.y);
			if(status->draw.one)
				(*status->draw.one)(w,
						    status->at_x, status->at_y, Highlight);
		}
		break;

	case ButtonRelease:
		if(QuerySet(status->at_x, status->at_y)) {
			if(status->draw.one)
				(*status->draw.one)(w,
						    status->at_x, status->at_y, Highlight);

			status->value	= Value(BW, event->xbutton.button);
			status->btime	= event->xbutton.time;
			status->at_x	= InBitmapX(BW, event->xbutton.x);
			status->at_y	= InBitmapY(BW, event->xbutton.y);
			status->success = True;

			BWTerminateRequest(w, TRUE);
		}
		break;

	case MotionNotify:
		if(QuerySet(status->at_x, status->at_y)) {
			if(!QueryInSquare(BW, event->xmotion.x, event->xmotion.y,
					  status->at_x, status->at_y)) {
				if(status->draw.one)
					(*status->draw.one)(w,
							    status->at_x, status->at_y, Highlight);
				status->at_x = InBitmapX(BW, event->xmotion.x);
				status->at_y = InBitmapY(BW, event->xmotion.y);
				if(status->draw.one)
					(*status->draw.one)(w,
							    status->at_x, status->at_y, Highlight);
			}
		}
		break;
	}
}

void OnePointEngage(Widget w, BWStatus* status, BWOnePointProc draw, unsigned int* state) {
	status->at_x	 = NotSet;
	status->at_y	 = NotSet;
	status->draw.one = draw;
	status->success	 = False;
	status->state	 = *state;

	XtAddEventHandler(w,
			  ButtonPressMask | ButtonReleaseMask |
			      ExposureMask | PointerMotionMask,
			  FALSE, OnePointHandler, (XtPointer)status);
}

void OnePointImmediateEngage(Widget w, BWStatus* status, BWOnePointProc draw, unsigned int* state) {
	status->at_x	 = 0;
	status->at_y	 = 0;
	status->draw.one = draw;
	status->success	 = False;
	status->state	 = *state;

	if(status->draw.one)
		(*status->draw.one)(w,
				    status->at_x, status->at_y, Highlight);

	XtAddEventHandler(w,
			  ButtonPressMask | ButtonReleaseMask |
			      ExposureMask | PointerMotionMask,
			  FALSE, OnePointHandler, (XtPointer)status);
}

void OnePointTerminate(Widget w, BWStatus* status, BWOnePointProc draw) {

	if(status->success && draw) {
		BWStoreToBuffer(w);
		(*draw)(w,
			status->at_x, status->at_y,
			status->value);
		BWChangeNotify(w, NULL, NULL);
		BWSetChanged(w);
	} else if(QuerySet(status->at_x, status->at_y))
		if(status->draw.one)
			(*status->draw.one)(w,
					    status->at_x, status->at_y, Highlight);

	XtRemoveEventHandler(w,
			     ButtonPressMask | ButtonReleaseMask |
				 ExposureMask | PointerMotionMask,
			     FALSE, OnePointHandler, (XtPointer)status);
}

void OnePointTerminateTransparent(Widget w, BWStatus* status, BWOnePointProc draw) {

	if(status->success && draw)
		(*draw)(w,
			status->at_x, status->at_y,
			status->value);
	else if(QuerySet(status->at_x, status->at_y))
		if(status->draw.one)
			(*status->draw.one)(w,
					    status->at_x, status->at_y, Highlight);

	XtRemoveEventHandler(w,
			     ButtonPressMask | ButtonReleaseMask |
				 ExposureMask | PointerMotionMask,
			     FALSE, OnePointHandler, (XtPointer)status);
}

void TwoPointsHandler(Widget w, XtPointer client_data, XEvent* event, Boolean* cont) /* ARGSUSED */
{
	BitmapWidget BW	    = (BitmapWidget)w;
	BWStatus*    status = (BWStatus*)client_data;

	(void)cont;
	if(DEBUG)
		fprintf(stderr, "2PH ");

	switch(event->type) {

	case Expose:
		if(QuerySet(status->from_x, status->from_y) &&
		   QuerySet(status->to_x, status->to_y)) {
			BWClip(w, event->xexpose.x, event->xexpose.y,
			       event->xexpose.width, event->xexpose.height);
			if(status->draw.two)
				(*status->draw.two)(w,
						    status->from_x, status->from_y,
						    status->to_x, status->to_y, Highlight);
			BWUnclip(w);
		}
		break;

	case ButtonPress:
		if(event->xbutton.state != status->state) return;
		if(!QuerySet(status->from_x, status->from_y)) {
			status->value  = Value(BW, event->xbutton.button);
			status->btime  = event->xbutton.time;
			status->from_x = InBitmapX(BW, event->xbutton.x);
			status->from_y = InBitmapY(BW, event->xbutton.y);
			status->to_x   = InBitmapX(BW, event->xbutton.x);
			status->to_y   = InBitmapY(BW, event->xbutton.y);
			if(status->draw.two)
				(*status->draw.two)(w,
						    status->from_x, status->from_y,
						    status->to_x, status->to_y, Highlight);
		}
		break;

	case ButtonRelease:
		if(QuerySet(status->from_x, status->from_y)) {
			if(status->draw.two)
				(*status->draw.two)(w,
						    status->from_x, status->from_y,
						    status->to_x, status->to_y, Highlight);
			status->value	= Value(BW, event->xbutton.button);
			status->btime	= event->xbutton.time;
			status->to_x	= InBitmapX(BW, event->xbutton.x);
			status->to_y	= InBitmapY(BW, event->xbutton.y);
			status->success = True;

			BWTerminateRequest(w, TRUE);
		}
		break;

	case MotionNotify:
		if(QuerySet(status->from_x, status->from_y)) {
			if(QuerySet(status->to_x, status->to_y)) {
				if(!QueryInSquare(BW, event->xmotion.x, event->xmotion.y,
						  status->to_x, status->to_y)) {
					if(status->draw.two)
						(*status->draw.two)(w,
								    status->from_x, status->from_y,
								    status->to_x, status->to_y, Highlight);
					status->to_x = InBitmapX(BW, event->xmotion.x);
					status->to_y = InBitmapY(BW, event->xmotion.y);
					if(status->draw.two)
						(*status->draw.two)(w,
								    status->from_x, status->from_y,
								    status->to_x, status->to_y, Highlight);
				}
			} else {
				status->to_x = InBitmapX(BW, event->xmotion.x);
				status->to_y = InBitmapY(BW, event->xmotion.y);
				if(status->draw.two)
					(*status->draw.two)(w,
							    status->from_x, status->from_y,
							    status->to_x, status->to_y, Highlight);
			}
		}
		break;
	}
}

void TwoPointsEngage(Widget w, BWStatus* status, BWTwoPointProc draw, unsigned int* state) {

	status->from_x	 = NotSet;
	status->from_y	 = NotSet;
	status->to_x	 = NotSet;
	status->to_y	 = NotSet;
	status->draw.two = draw;
	status->success	 = False;
	status->state	 = *state;

	XtAddEventHandler(w,
			  ButtonPressMask | ButtonReleaseMask |
			      ExposureMask | PointerMotionMask,
			  FALSE, TwoPointsHandler, (XtPointer)status);
}

void TwoPointsTerminate(Widget w, BWStatus* status, BWTwoPointProc draw) {

	if(status->success && draw) {
		BWStoreToBuffer(w);
		(*draw)(w,
			status->from_x, status->from_y,
			status->to_x, status->to_y,
			status->value);
		BWChangeNotify(w, NULL, NULL);
		BWSetChanged(w);
	} else if(QuerySet(status->from_x, status->from_y) &&
		  QuerySet(status->to_x, status->to_y))
		if(status->draw.two)
			(*status->draw.two)(w,
					    status->from_x, status->from_y,
					    status->to_x, status->to_y, Highlight);

	XtRemoveEventHandler(w,
			     ButtonPressMask | ButtonReleaseMask |
				 ExposureMask | PointerMotionMask,
			     FALSE, TwoPointsHandler, (XtPointer)status);
}

void TwoPointsTerminateTransparent(Widget w, BWStatus* status, BWTwoPointProc draw) {

	if(status->success && draw)
		(*draw)(w,
			status->from_x, status->from_y,
			status->to_x, status->to_y,
			status->value);
	else if(QuerySet(status->from_x, status->from_y) &&
		QuerySet(status->to_x, status->to_y))
		if(status->draw.two)
			(*status->draw.two)(w,
					    status->from_x, status->from_y,
					    status->to_x, status->to_y, Highlight);

	XtRemoveEventHandler(w,
			     ButtonPressMask | ButtonReleaseMask |
				 ExposureMask | PointerMotionMask,
			     FALSE, TwoPointsHandler, (XtPointer)status);
}

void TwoPointsTerminateTimed(Widget w, BWStatus* status, BWTwoPointTimedProc draw) {

	if(status->success && draw)
		(*draw)(w,
			status->from_x, status->from_y,
			status->to_x, status->to_y,
			status->btime);
	else if(QuerySet(status->from_x, status->from_y) &&
		QuerySet(status->to_x, status->to_y))
		if(status->draw.two)
			(*status->draw.two)(w,
					    status->from_x, status->from_y,
					    status->to_x, status->to_y, Highlight);

	XtRemoveEventHandler(w,
			     ButtonPressMask | ButtonReleaseMask |
				 ExposureMask | PointerMotionMask,
			     FALSE, TwoPointsHandler, (XtPointer)status);
}

/* ARGSUSED */
void Interface(Widget w, XPointer status, void (*action)(Widget)) {
	(void)status;
	(*action)(w);
}

void Paste(Widget w, Position at_x, Position at_y, int value) {
	BitmapWidget BW = (BitmapWidget)w;
	BWStatus*    my_status;
	BWRequest    request;

	my_status = (BWStatus*)
			BW->bitmap.request_stack[BW->bitmap.current]
			    .status;

	my_status->draw.one = NULL;

	request = (BWRequest)
		      BW->bitmap.request_stack[BW->bitmap.current]
			  .request->terminate_client_data;

	BWTerminateRequest(w, FALSE);

	if((at_x == max(BW->bitmap.mark.from_x, min(at_x, BW->bitmap.mark.to_x))) &&
	   (at_y == max(BW->bitmap.mark.from_y, min(at_y, BW->bitmap.mark.to_y)))) {

		BWStatus* status;

		if(DEBUG)
			fprintf(stderr, "Prepaste request: %s\n", request);

		BWEngageRequest(w, request, False, (char*)&(my_status->state), sizeof(int));

		status = (BWStatus*)
			     BW->bitmap.request_stack[BW->bitmap.current]
				 .status;

		status->at_x  = at_x;
		status->at_y  = at_y;
		status->value = value;
		(*status->draw.one)(w, at_x, at_y, Highlight);
	} else {

		BWStatus* status;

		BWEngageRequest(w, MarkRequest, False, (char*)&(my_status->state), sizeof(int));

		status = (BWStatus*)
			     BW->bitmap.request_stack[BW->bitmap.current]
				 .status;

		status->from_x = status->to_x = at_x;
		status->from_y = status->to_y = at_y;
		status->value		      = value;
		(*status->draw.two)(w, at_x, at_y, at_x, at_y, Highlight);
	}
}

static void DragTwoPointsHandler(Widget w, XtPointer client_data, XEvent* event, Boolean* cont) /* ARGSUSED */
{
	BitmapWidget BW	    = (BitmapWidget)w;
	BWStatus*    status = (BWStatus*)client_data;

	(void)cont;
	if(DEBUG)
		fprintf(stderr, "D2PH ");

	switch(event->type) {

	case ButtonPress:
		if(event->xbutton.state != status->state) return;
		if(!QuerySet(status->from_x, status->from_y)) {
			BWStoreToBuffer(w);
			status->value	= Value(BW, event->xbutton.button);
			status->btime	= event->xbutton.time;
			status->from_x	= InBitmapX(BW, event->xbutton.x);
			status->from_y	= InBitmapY(BW, event->xbutton.y);
			status->to_x	= InBitmapX(BW, event->xbutton.x);
			status->to_y	= InBitmapY(BW, event->xbutton.y);
			status->success = (status->draw.two != NULL);
			if(status->draw.two)
				(*status->draw.two)(w,
						    status->from_x, status->from_y,
						    status->to_x, status->to_y, status->value);
		}
		break;

	case ButtonRelease:
		if(QuerySet(status->from_x, status->from_y)) {
			status->value	= Value(BW, event->xbutton.button);
			status->btime	= event->xbutton.time;
			status->from_x	= status->to_x;
			status->from_y	= status->to_y;
			status->to_x	= InBitmapX(BW, event->xbutton.x);
			status->to_y	= InBitmapY(BW, event->xbutton.y);
			status->success = True;

			BWTerminateRequest(w, TRUE);
		}
		break;

	case MotionNotify:
		if(QuerySet(status->from_x, status->from_y)) {
			if(QuerySet(status->to_x, status->to_y)) {
				if(!QueryInSquare(BW, event->xmotion.x, event->xmotion.y,
						  status->to_x, status->to_y)) {
					status->from_x = status->to_x;
					status->from_y = status->to_y;
					status->to_x   = InBitmapX(BW, event->xmotion.x);
					status->to_y   = InBitmapY(BW, event->xmotion.y);
					if(status->draw.two)
						(*status->draw.two)(w,
								    status->from_x, status->from_y,
								    status->to_x, status->to_y, status->value);
				}
			}
		}
		break;
	}
}

void DragTwoPointsEngage(Widget w, BWStatus* status, BWTwoPointProc draw, unsigned int* state) {

	status->from_x	 = NotSet;
	status->from_y	 = NotSet;
	status->to_x	 = NotSet;
	status->to_y	 = NotSet;
	status->draw.two = draw;
	status->success	 = False;
	status->state	 = *state;

	XtAddEventHandler(w,
			  ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
			  FALSE, DragTwoPointsHandler, (XtPointer)status);
}

void DragTwoPointsTerminate(Widget w, BWStatus* status, BWTwoPointProc draw) {

	if(status->success && draw) {
		if((status->from_x != status->to_x) ||
		   (status->from_y != status->to_y))
			(*draw)(w,
				status->from_x, status->from_y,
				status->to_x, status->to_y,
				status->value);
		BWChangeNotify(w, NULL, NULL);
		BWSetChanged(w);
	}

	XtRemoveEventHandler(w,
			     ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
			     FALSE, DragTwoPointsHandler, (XtPointer)status);
}

/*****************************************************************************/
