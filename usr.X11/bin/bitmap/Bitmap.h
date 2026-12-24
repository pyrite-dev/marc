/*
 * $XConsortium: Bitmap.h,v 1.11 91/05/04 19:36:52 rws Exp $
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

#ifndef _Bitmap_h
#define _Bitmap_h

/****************************************************************
 *
 * Bitmap widget
 *
 ****************************************************************/

#include <X11/Xaw/Simple.h>

/* Resources:

 Name		     Class		RepType		Default Value
 ----		     -----		-------		-------------
 background	     Background		Pixel		XtDefaultBackground
 foreground          Foredround         Pixel           XtDefaultForeground
 highlight           Highlight          Pixel           XtDefaultForeground
 frame               Frame              Pixel           XtDefaultForeground
 border		     BorderColor	Pixel		XtDefaultForeground
 borderWidth	     BorderWidth	Dimension	1
 mappedWhenManaged   MappedWhenManaged	Boolean		True
 resize              Resize             Boolean         True
 sensitive	     Sensitive		Boolean		True
 width		     Width		Dimension	0
 height		     Height		Dimension	0
 size                Size               String          32x32
 squareWidht         SquareWidht        Dimension       16
 squareHeight        SquareHeight       Dimension       16
 x		     Position		Position	320
 y		     Position		Position	320
 xHot                XHot               Position        NotSet
 yHot                YHot               Position        NotSet
 margin              Margin             Dimension       16
 grid                Grid               Boolean         True
 gridTolerance       GridTolerance      Dimension       8
 dashed              Dashed             Boolean         True
 dashes              Dashes             Bitmap          XtUnspecifiedPixmap
 stippled            Stippled           Boolean         True
 stipple             Sripple            Bitmap          XtUnspecifiedPixmap
 proportional        Proportional       Boolean         True
 axes                Axes               Boolean         True
 button1Function     Button1Function    ButtonFunction  Set
 button2Function     Button2Function    ButtonFunction  Invert
 button3Function     Button3Function    ButtonFunction  Clear
 button4Function     Button4Function    ButtonFunction  Invert
 button5Function     Button5Function    ButtonFunction  Invert
 filename            Filename           String          None
 basename            Basename           String          None
*/

/* define any special resource names here that are not in <X11/StringDefs.h> */

#define XtNbitmapResource  "bitmapResource"
#define XtNstipple	   "stipple"
#define XtNstippled	   "stippled"
#define XtNdashes	   "dashes"
#define XtNdashed	   "dashed"
#define XtNgrid		   "grid"
#define XtNgridTolerance   "gridTolerance"
#define XtNaxes		   "axes"
#define XtNbitmapSize	   "bitmapSize"
#define XtNsize		   "size"
#define XtNsquareWidth	   "squareWidth"
#define XtNsquareHeight	   "squareHeight"
#define XtNxHot		   "xHot"
#define XtNyHot		   "yHot"
#define XtNbutton1Function "button1Function"
#define XtNbutton2Function "button2Function"
#define XtNbutton3Function "button3Function"
#define XtNbutton4Function "button4Function"
#define XtNbutton5Function "button5Function"
#define XtNfilename	   "filename"
#define XtNbasename	   "basename"
#define XtNmouseForeground "mouseForeground"
#define XtNmouseBackground "mouseBackground"
#define XtNframe	   "frame"
#define XtNmargin	   "margin"
#define XtNproportional	   "proportional"

#define XtCBitmapResource  "BitmapResource"
#define XtCHighlight	   "Highlight"
#define XtCStipple	   "Stipple"
#define XtCStippled	   "Stippled"
#define XtCDashes	   "Dashes"
#define XtCDashed	   "Dashed"
#define XtCGrid		   "Grid"
#define XtCGridTolerance   "GridTolerance"
#define XtCAxes		   "Axes"
#define XtBitmapSize	   "BitmapSize"
#define XtCSize		   "Size"
#define XtCSquareWidth	   "SquareWidth"
#define XtCSquareHeight	   "SquareHeight"
#define XtCXHot		   "XHot"
#define XtCYHot		   "YHot"
#define XtCButton1Function "Button1Function"
#define XtCButton2Function "Button2Function"
#define XtCButton3Function "Button3Function"
#define XtCButton4Function "Button4Function"
#define XtCButton5Function "Button5Function"
#define XtCFilename	   "Filename"
#define XtCBasename	   "Basename"
#define XtCFrame	   "Frame"
#ifndef XtCMargin
#define XtCMargin "Margin"
#endif
#define XtCProportional "Proportional"

#define XtRButtonFunction "ButtonFunction"

/* bitmap defines */

#define NotSet	  -1
#define Clear	  0
#define Set	  1
#define Invert	  2
#define Highlight 3
#define On	  True
#define Off	  False

#define XtClear	 "clear"
#define XtSet	 "set"
#define XtInvert "invert"

#define MarkRequest	       "MarkRequest"
#define StoreRequest	       "StoreRequest"
#define RestoreRequest	       "RestoreRequest"
#define CopyRequest	       "CopyRequest"
#define MoveRequest	       "MoveRequest"
#define PointRequest	       "PointRequest"
#define LineRequest	       "LineRequest"
#define CurveRequest	       "CurveRequest"
#define RectangleRequest       "RectangleRequest"
#define FilledRectangleRequest "FilledRectangleRequest"
#define CircleRequest	       "CircleRequest"
#define FilledCircleRequest    "FilledCircleRequest"
#define FloodFillRequest       "FloodFillRequest"
#define HotSpotRequest	       "HotSpotRequest"
#define ZoomInRequest	       "ZoomInRequest"
#define PasteRequest	       "PasteRequest"
#define ImmediateCopyRequest   "ImmediateCopyRequest"
#define ImmediateMoveRequest   "ImmediateMoveRequest"

/* bitmap exports */

typedef struct _BWRequestRec BWRequestRec;
typedef char*		     BWRequest;

extern void    BWAbort(Widget w);
extern Boolean BWAddRequest(Widget w, BWRequest name, Boolean trap, XPointer call_data, Cardinal call_data_size);
extern void    BWAxes(Widget w, Boolean _switch);
extern void    BWBlindLine(Widget w, Position from_x, Position from_y, Position to_x, Position to_y, int value);
extern void    BWChangeBasename(Widget w, String str);
extern void    BWChangeFilename(Widget w, String str);
extern void    BWChangeNotify(Widget w, XPointer client_data, XPointer call_data);
extern void    BWClear(Widget w);
extern void    BWClearChanged(Widget w);
extern void    BWClearHotSpot(Widget w);
extern void    BWClearMarked(Widget w);
extern void    BWClip(Widget w, Position x, Position y, Dimension width, Dimension height);
extern void    BWCopy(Widget w, Position at_x, Position at_y, int value);
extern void    BWDashed(Widget w, Boolean _switch);
extern void    BWDebug(Widget w);
extern void    BWDown(Widget w);
extern void    BWDragMarked(Widget w, Position at_x, Position at_y);
extern void    BWDragStored(Widget w, Position at_x, Position at_y);
extern void    BWDrawCircle(Widget w, Position origin_x, Position origin_y, Position point_x, Position point_y, int value);
extern void    BWDrawFilledCircle(Widget w, Position origin_x, Position origin_y, Position point_x, Position point_y, int value);
extern void    BWDrawFilledRectangle(Widget w, Position from_x, Position from_y, Position to_x, Position to_y, int value);
extern void    BWDrawGrid(Widget w, Position from_x, Position from_y, Position to_x, Position to_y);
extern void    BWDrawHotSpot(Widget w, Position x, Position y, int value);
extern void    BWDrawLine(Widget w, Position from_x, Position from_y, Position to_x, Position to_y, int value);
extern void    BWDrawPoint(Widget w, Position x, Position y, int value);
extern void    BWDrawRectangle(Widget w, Position from_x, Position from_y, Position to_x, Position to_y, int value);
extern Boolean BWEngageRequest(Widget w, BWRequest name, Boolean trap, XPointer call_data, Cardinal call_data_size);
extern void    BWFlipHoriz(Widget w);
extern void    BWFlipVert(Widget w);
extern void    BWFloodFill(Widget w, Position x, Position y, int value);
extern void    BWFold(Widget w);
extern String  BWGetBasename(Widget w, String* str);
extern int     BWGetBit(Widget w, Position x, Position y);
extern String  BWGetFilename(Widget w, String* str);
extern String  BWGetFilepath(Widget w, String* str);
extern XImage* BWGetImage(Widget w);
extern Pixmap  BWGetPixmap(Widget w);
extern Pixmap  BWGetUnzoomedPixmap(Widget w);
extern void    BWGrabSelection(Widget w, Time btime);
extern void    BWGrid(Widget w, Boolean _switch);
extern void    BWHighlightAxes(Widget w);
extern void    BWInvert(Widget w);
extern void    BWLeft(Widget w);
extern void    BWMark(Widget w, Position from_x, Position from_y, Position to_x, Position to_y);
extern void    BWMarkAll(Widget w);
extern void    BWMove(Widget w, Position at_x, Position at_y, int value);
extern void    BWNotify(Widget w, XtCallbackProc proc);
extern Boolean BWParseSize(String size, Dimension* width, Dimension* height);
extern void    BWProportional(Widget w, Boolean _switch);
extern Boolean BWQueryAxes(Widget w);
extern Boolean BWQueryChanged(Widget w);
extern Boolean BWQueryDashed(Widget w);
extern Boolean BWQueryGrid(Widget w);
extern Boolean BWQueryMarked(Widget w);
extern Boolean BWQueryProportional(Widget w);
extern Boolean BWQuerySelection(Widget w, Time btime);
extern Boolean BWQueryStippled(Widget w);
extern Boolean BWQueryStored(Widget w);
extern Boolean BWQueryZooming(Widget w);
extern int     BWReadFile(Widget w, String filename, String basename);
extern void    BWRedraw(Widget w);
extern void    BWRedrawAxes(Widget w);
extern void    BWRedrawGrid(Widget w, Position x, Position y, Dimension width, Dimension height);
extern void    BWRedrawHotSpot(Widget w);
extern void    BWRedrawMark(Widget w);
extern void    BWRedrawSquares(Widget w, Position x, Position y, Dimension width, Dimension height);
extern void    BWRemoveAllRequests(Widget w);
extern Boolean BWRemoveRequest(Widget w);
extern void    BWRequestSelection(Widget w, Time btime, Boolean wait);
extern void    BWRescale(Widget w, Dimension width, Dimension height);
extern void    BWResize(Widget w, Dimension width, Dimension height);
extern void    BWRestore(Widget w, Position at_x, Position at_y, int value);
extern void    BWRight(Widget w);
extern void    BWRotateLeft(Widget w);
extern void    BWRotateRight(Widget w);
extern void    BWSelect(Widget w, Position from_x, Position from_y, Position to_x, Position to_y, Time btime);
extern void    BWSet(Widget w);
extern void    BWSetChanged(Widget w);
extern void    BWSetHotSpot(Widget w, Position x, Position y);
extern int     BWSetImage(Widget w, XImage* image);
extern void    BWStore(Widget w);
extern int     BWStoreFile(Widget w, String filename, String* basename);
extern void    BWStoreToBuffer(Widget w);
extern void    BWSwitchAxes(Widget w);
extern void    BWSwitchDashed(Widget w);
extern void    BWSwitchGrid(Widget w);
extern void    BWSwitchProportional(Widget w);
extern void    BWSwitchStippled(Widget w);
extern void    BWTMark(Widget w, XEvent* event);
extern void    BWTMarkAll(Widget w, XEvent* event);
extern void    BWTPaste(Widget w, XEvent* event);
extern void    BWTUnmark(Widget w);
extern Boolean BWTerminateRequest(Widget w, Boolean cont);
extern void    BWUnclip(Widget w);
extern void    BWUndo(Widget w);
extern void    BWUnmark(Widget w);
extern String  BWUnparseStatus(Widget w);
extern void    BWUp(Widget w);
extern int     BWWriteFile(Widget w, String filename, String basename);
extern void    BWZoomIn(Widget w, Position from_x, Position from_y, Position to_x, Position to_y);
extern void    BWZoomMarked(Widget w);
extern void    BWZoomOut(Widget w);

/* declare specific BitmapWidget class and instance datatypes */

typedef struct _BitmapClassRec* BitmapWidgetClass;
typedef struct _BitmapRec*	BitmapWidget;
/* declare the class constant */

extern WidgetClass bitmapWidgetClass;

#endif /* _Bitmap_h */
