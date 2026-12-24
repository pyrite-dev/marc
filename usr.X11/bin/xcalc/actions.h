/*
 * $XConsortium: actions.h,v 1.5 91/01/10 11:51:05 rws Exp $
 *
 * actions.h - action table declaring externally available procedures for xcalc
 *
 * Copyright 1989 by the Massachusetts Institute of Technology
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
 * M.I.T. DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING ALL
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL M.I.T.
 * BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION
 * OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 * CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * Author:  Donna Converse, MIT X Consortium
 */

#include <X11/Intrinsic.h>

void add(Widget w, XEvent* e, String* vector, Cardinal* count);
void back(Widget w, XEvent* e, String* vector, Cardinal* count);
void bell(Widget w, XEvent* e, String* vector, Cardinal* count);
void clearit(Widget w, XEvent* e, String* vector, Cardinal* count);
void cosine(Widget w, XEvent* e, String* vector, Cardinal* count);
void decimal(Widget w, XEvent* e, String* vector, Cardinal* count);
void degree(Widget w, XEvent* e, String* vector, Cardinal* count);
void digit(Widget w, XEvent* e, String* vector, Cardinal* count);
void divide(Widget w, XEvent* e, String* vector, Cardinal* count);
void e(Widget w, XEvent* e, String* vector, Cardinal* count);
void enter(Widget w, XEvent* e, String* vector, Cardinal* count);
void epower(Widget w, XEvent* e, String* vector, Cardinal* count);
void equal(Widget w, XEvent* e, String* vector, Cardinal* count);
void exchange(Widget w, XEvent* e, String* vector, Cardinal* count);
void factorial(Widget w, XEvent* e, String* vector, Cardinal* count);
void inverse(Widget w, XEvent* e, String* vector, Cardinal* count);
void leftParen(Widget w, XEvent* e, String* vector, Cardinal* count);
void logarithm(Widget w, XEvent* e, String* vector, Cardinal* count);
void multiply(Widget w, XEvent* e, String* vector, Cardinal* count);
void naturalLog(Widget w, XEvent* e, String* vector, Cardinal* count);
void negate(Widget w, XEvent* e, String* vector, Cardinal* count);
void nop(Widget w, XEvent* e, String* vector, Cardinal* count);
void off(Widget w, XEvent* e, String* vector, Cardinal* count);
void pi(Widget w, XEvent* e, String* vector, Cardinal* count);
void power(Widget w, XEvent* e, String* vector, Cardinal* count);
void quit(Widget w, XEvent* e, String* vector, Cardinal* count);
void recall(Widget w, XEvent* e, String* vector, Cardinal* count);
void reciprocal(Widget w, XEvent* e, String* vector, Cardinal* count);
void rightParen(Widget w, XEvent* e, String* vector, Cardinal* count);
void roll(Widget w, XEvent* e, String* vector, Cardinal* count);
void scientific(Widget w, XEvent* e, String* vector, Cardinal* count);
void selection(Widget w, XEvent* e, String* vector, Cardinal* count);
void sine(Widget w, XEvent* e, String* vector, Cardinal* count);
void square(Widget w, XEvent* e, String* vector, Cardinal* count);
void squareRoot(Widget w, XEvent* e, String* vector, Cardinal* count);
void store(Widget w, XEvent* e, String* vector, Cardinal* count);
void subtract(Widget w, XEvent* e, String* vector, Cardinal* count);
void sum(Widget w, XEvent* e, String* vector, Cardinal* count);
void tangent(Widget w, XEvent* e, String* vector, Cardinal* count);
void tenpower(Widget w, XEvent* e, String* vector, Cardinal* count);
void XexchangeY(Widget w, XEvent* e, String* vector, Cardinal* count);

extern XtActionsRec Actions[41];
