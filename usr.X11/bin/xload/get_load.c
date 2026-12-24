/*
 * get_load - get system load
 *
 * $XConsortium: get_load.c,v 1.26 91/07/25 14:20:25 rws Exp $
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
 * Authors:  Many and varied...
 *
 * Call InitLoadPoint() to initialize.
 * GetLoadPoint() is a callback for the StripChart widget.
 */

#include <X11/Intrinsic.h>
#include <stdio.h>
#include <stdlib.h>

void InitLoadPoint(void) {
	double loadavg[1];

	if(getloadavg(loadavg, 1) < 1) {
		fprintf(stderr, "xload: cannot get load average\n");
		exit(1);
	}
}

/* ARGSUSED */
void GetLoadPoint(Widget w, XtPointer closure, XtPointer call_data) {
	double loadavg[1];

	(void)w;
	(void)closure;
	if(getloadavg(loadavg, 1) < 1)
		*(double*)call_data = 0.0;
	else
		*(double*)call_data = loadavg[0];
}
