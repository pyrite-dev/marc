/* $XConsortium: init_win.c,v 5.2 91/04/14 11:13:45 rws Exp $ */

/***********************************************************
Copyright 1989,1990, 1991 by Sun Microsystems, Inc. and the X Consortium.

			All Rights Reserved

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose and without fee is hereby granted,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation, and that the names of Sun Microsystems,
the X Consortium, and MIT not be used in advertising or publicity
pertaining to distribution of the software without specific, written
prior permission.

SUN MICROSYSTEMS DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT
SHALL SUN MICROSYSTEMS BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL
DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.

******************************************************************/

/*
 * Marc: window creation for the PEXlib beach_ball.  The PHIGS
 * original only used this under USE_X_DRAWABLE; now it is the
 * only path, and it also exports depth/visual/colormap for the
 * colour approximation setup.
 */
#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>

#define WIN_X 200
#define WIN_Y 200
#define WIN_W 400
#define WIN_H 400

Display* appl_display;
Window	 appl_window;
int	 appl_depth;
Visual*	 appl_visual;
Colormap appl_cmap;

void init_window(void) {
	XSetWindowAttributes xswa;
	int		     screen;

	appl_display = XOpenDisplay(NULL);
	if(appl_display == NULL) {
		fprintf(stderr, "beach_ball: cannot open display\n");
		exit(1);
	}
	screen		   = DefaultScreen(appl_display);
	appl_depth	   = DefaultDepth(appl_display, screen);
	appl_visual	   = DefaultVisual(appl_display, screen);
	appl_cmap	   = DefaultColormap(appl_display, screen);
	xswa.backing_store = NotUseful;
	xswa.event_mask	   = ExposureMask | StructureNotifyMask |
			  KeyPressMask | ButtonPressMask;
	xswa.background_pixel = BlackPixel(appl_display, screen);
	xswa.border_pixel     = WhitePixel(appl_display, screen);
	appl_window	      = XCreateWindow(appl_display,
					      RootWindow(appl_display, screen), WIN_X, WIN_Y, WIN_W, WIN_H,
					      1, appl_depth, InputOutput, appl_visual,
					      CWEventMask | CWBackingStore | CWBorderPixel | CWBackPixel,
					      &xswa);
	XStoreName(appl_display, appl_window, "BeachBall");
	XMapWindow(appl_display, appl_window);
	XFlush(appl_display);
}
