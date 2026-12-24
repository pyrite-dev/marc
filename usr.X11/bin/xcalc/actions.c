/*
 * $XConsortium: actions.c,v 1.8 91/03/22 18:27:15 converse Exp $
 *
 * actions.c - externally available procedures for xcalc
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
#include <setjmp.h>
#include "xcalc.h"
#include "actions.h"

#ifndef IEEE
#define XCALC_PRE_OP(keynum) \
	{ \
		if(pre_op(keynum)) return; \
		if(setjmp(env)) { \
			fail_op(); \
			return; \
		} \
	}
#else
#define XCALC_PRE_OP(keynum) \
	if(pre_op(keynum)) return;
#endif

/*ARGSUSED*/
void add(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kADD);
	rpn ? twof(kADD) : twoop(kADD);
	post_op();
}

/*ARGSUSED*/
void back(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kBKSP);
	bkspf();
	post_op();
}

/*ARGSUSED*/
void bell(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	ringbell();
}

/*ARGSUSED*/
void clearit(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kCLR);
	clearf();
	post_op();
}

/*ARGSUSED*/
void cosine(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kCOS);
	oneop(kCOS);
	post_op();
}

/*ARGSUSED*/
void decimal(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kDEC);
	decf();
	post_op();
}

/*ARGSUSED*/
void degree(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kDRG);
	drgf();
	post_op();
}

/*ARGSUSED*/
void digit(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)count;
	switch(vector[0][0]) {
	case '1':
		XCALC_PRE_OP(kONE);
		numeric(kONE);
		break;
	case '2':
		XCALC_PRE_OP(kTWO);
		numeric(kTWO);
		break;
	case '3':
		XCALC_PRE_OP(kTHREE);
		numeric(kTHREE);
		break;
	case '4':
		XCALC_PRE_OP(kFOUR);
		numeric(kFOUR);
		break;
	case '5':
		XCALC_PRE_OP(kFIVE);
		numeric(kFIVE);
		break;
	case '6':
		XCALC_PRE_OP(kSIX);
		numeric(kSIX);
		break;
	case '7':
		XCALC_PRE_OP(kSEVEN);
		numeric(kSEVEN);
		break;
	case '8':
		XCALC_PRE_OP(kEIGHT);
		numeric(kEIGHT);
		break;
	case '9':
		XCALC_PRE_OP(kNINE);
		numeric(kNINE);
		break;
	case '0':
		XCALC_PRE_OP(kZERO);
		numeric(kZERO);
		break;
	}
	post_op();
}

/*ARGSUSED*/
void divide(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kDIV);
	rpn ? twof(kDIV) : twoop(kDIV);
	post_op();
}

/*ARGSUSED*/
void e(Widget w, XEvent* ev, String* vector, Cardinal* count) {
	(void)w;
	(void)ev;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kE);
	oneop(kE);
	post_op();
}

/*ARGSUSED*/
void enter(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kENTR);
	entrf();
	post_op();
}

/*ARGSUSED*/
void epower(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kEXP);
	oneop(kEXP);
	post_op();
}

/*ARGSUSED*/
void equal(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kEQU);
	equf();
	post_op();
}

/*ARGSUSED*/
void exchange(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kEXC);
	oneop(kEXC);
	post_op();
}

/*ARGSUSED*/
void factorial(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kFACT);
	oneop(kFACT);
	post_op();
}

/*ARGSUSED*/
void inverse(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kINV);
	invf();
	post_op();
}

/*ARGSUSED*/
void leftParen(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kLPAR);
	lparf();
	post_op();
}

/*ARGSUSED*/
void logarithm(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kLOG);
	oneop(kLOG);
	post_op();
}

/*ARGSUSED*/
void multiply(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kMUL);
	rpn ? twof(kMUL) : twoop(kMUL);
	post_op();
}

/*ARGSUSED*/
void naturalLog(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kLN);
	oneop(kLN);
	post_op();
}

/*ARGSUSED*/
void negate(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kNEG);
	negf();
	post_op();
}

/*ARGSUSED*/
void nop(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	ringbell();
}

/*ARGSUSED*/
void off(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kOFF);
	offf();
	post_op();
}

/*ARGSUSED*/
void pi(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kPI);
	oneop(kPI);
	post_op();
}

/*ARGSUSED*/
void power(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kPOW);
	rpn ? twof(kPOW) : twoop(kPOW);
	post_op();
}

/*ARGSUSED*/
void quit(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)vector;
	(void)count;
	if(e->type == ClientMessage && (Atom)e->xclient.data.l[0] != wm_delete_window)
		ringbell();
	else
		Quit();
}

/*ARGSUSED*/
void recall(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kRCL);
	rpn ? memf(kRCL) : oneop(kRCL);
	post_op();
}

/*ARGSUSED*/
void reciprocal(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kRECIP);
	oneop(kRECIP);
	post_op();
}

/*ARGSUSED*/
void rightParen(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kRPAR);
	rparf();
	post_op();
}

/*ARGSUSED*/
void roll(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kROLL);
	rollf();
	post_op();
}

/*ARGSUSED*/
void scientific(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kEE);
	eef();
	post_op();
}

/*ARGSUSED*/
void selection(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)vector;
	(void)count;
	do_select(((XButtonReleasedEvent*)e)->time);
}

/*ARGSUSED*/
void sine(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kSIN);
	oneop(kSIN);
	post_op();
}

/*ARGSUSED*/
void square(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kSQR);
	oneop(kSQR);
	post_op();
}

/*ARGSUSED*/
void squareRoot(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kSQRT);
	oneop(kSQRT);
	post_op();
}

/*ARGSUSED*/
void store(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kSTO);
	rpn ? memf(kSTO) : oneop(kSTO);
	post_op();
}

/*ARGSUSED*/
void subtract(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kSUB);
	rpn ? twof(kSUB) : twoop(kSUB);
	post_op();
}

/*ARGSUSED*/
void sum(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kSUM);
	rpn ? memf(kSUM) : oneop(kSUM);
	post_op();
}

/*ARGSUSED*/
void tangent(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kTAN);
	oneop(kTAN);
	post_op();
}

/*ARGSUSED*/
void tenpower(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(k10X);
	oneop(k10X);
	post_op();
}

/*ARGSUSED*/
void XexchangeY(Widget w, XEvent* e, String* vector, Cardinal* count) {
	(void)w;
	(void)e;
	(void)vector;
	(void)count;
	XCALC_PRE_OP(kXXY);
	twof(kXXY);
	post_op();
}

/*
 * 	calculator action table
 */

XtActionsRec Actions[] = {
    {"add", add},		/* addition */
    {"back", back},		/* HP-specific backspace */
    {"bell", bell},		/* ring bell */
    {"clear", clearit},		/* TI-specific clear calculator state */
    {"cosine", cosine},		/* trigonometric function cosine */
    {"decimal", decimal},	/* decimal point */
    {"degree", degree},		/* degree, radian, grad switch */
    {"digit", digit},		/* numeric key */
    {"divide", divide},		/* division */
    {"e", e},			/* the natural number e */
    {"enter", enter},		/* HP-specific enter */
    {"epower", epower},		/* e raised to a power */
    {"equal", equal},		/* TI-specific = */
    {"exchange", exchange},	/* TI-specific exchange memory and display */
    {"factorial", factorial},	/* factorial function */
    {"inverse", inverse},	/* inverse */
    {"leftParen", leftParen},	/* TI-specific left parenthesis */
    {"logarithm", logarithm},	/* logarithm base 10 */
    {"multiply", multiply},	/* multiplication */
    {"naturalLog", naturalLog}, /* natural logarithm base e */
    {"negate", negate},		/* change sign */
    {"nop", nop},		/* no operation, rings bell */
    {"off", off},		/* clear state */
    {"pi", pi},			/* the number pi */
    {"power", power},		/* raise to an arbitrary power */
    {"quit", quit},		/* quit */
    {"recall", recall},		/* memory recall */
    {"reciprocal", reciprocal}, /* reciprocal function */
    {"rightParen", rightParen}, /* TI-specific left parenthesis */
    {"roll", roll},		/* HP-specific roll stack */
    {"scientific", scientific}, /* scientfic notation (EE) */
    {"selection", selection},	/* copy selection */
    {"sine", sine},		/* trigonometric function sine */
    {"square", square},		/* square */
    {"squareRoot", squareRoot}, /* square root */
    {"store", store},		/* memory store */
    {"subtract", subtract},	/* subtraction */
    {"sum", sum},		/* memory summation */
    {"tangent", tangent},	/* trigonometric function tangent */
    {"tenpower", tenpower},	/* 10 raised to to an arbitrary power */
    {"XexchangeY", XexchangeY}	/* HP-specific exchange X and Y registers */
};
