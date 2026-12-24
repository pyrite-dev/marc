/*
 * $XConsortium: xlsatoms.c,v 1.3 90/12/17 18:47:10 gildea Exp $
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
 * Author:  Jim Fulton, MIT X Consortium
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <X11/Xos.h>
#include <X11/Xlib.h>
#include <X11/Xproto.h>
#include <X11/Xmu/Error.h>

char* ProgramName;

static void usage(void);
void	    do_name(Display* dpy, char* format, char* name);
void	    do_range(Display* dpy, char* format, char* range);
void	    list_atoms(Display* dpy, char* format, int mask, long low, long high);
static int  parse_range(char* range, long* lowp, long* highp);
static int  catcher(Display* dpy, XErrorEvent* err);

static void usage(void) {
	fprintf(stderr, "usage:  %s [-options...]\n\n", ProgramName);
	fprintf(stderr, "where options include:\n");
	fprintf(stderr,
		"    -display dpy            X server to which to connect\n");
	fprintf(stderr,
		"    -format string          printf-style format to use\n");
	fprintf(stderr,
		"    -range [num]-[num]      atom values to list\n");
	fprintf(stderr,
		"    -name string            name of single atom to print\n");
	putc('\n', stderr);
	exit(1);
}

int main(int argc, char** argv) {
	char*	 displayname = NULL;
	char*	 format	     = "%lu\t%s";
	int	 i, doit;
	int	 didit = 0;
	Display* dpy   = NULL;

	ProgramName = argc > 0 ? argv[0] : "xlsatoms";

	for(doit = 0; doit < 2; doit++) { /* pre-parse to get display */
		for(i = 1; i < argc; i++) {
			char* arg = argv[i];

			if(arg[0] == '-') {
				switch(arg[1]) {
				case 'd': /* -display dpy */
					if(++i >= argc) usage();
					if(!doit) displayname = argv[i];
					continue;
				case 'f': /* -format string */
					if(++i >= argc) usage();
					if(doit) format = argv[i];
					continue;
				case 'r': /* -range num-[num] */
					if(++i >= argc) usage();
					if(doit) {
						do_range(dpy, format, argv[i]);
						didit = 1;
					}
					continue;
				case 'n': /* -name string */
					if(++i >= argc) usage();
					if(doit) {
						do_name(dpy, format, argv[i]);
						didit = 1;
					}
					continue;
				}
			}
			usage();
		}
		if(!doit) {
			dpy = XOpenDisplay(displayname);
			if(!dpy) {
				fprintf(stderr, "%s:  unable to open display \"%s\"\n",
					ProgramName, XDisplayName(displayname));
				exit(1);
			}
		} else if(!didit) /* no options, default is list all */
			list_atoms(dpy, format, 0, 0, 0);
	}

	XCloseDisplay(dpy);
	exit(0);
}

void do_name(Display* dpy, char* format, char* name) {
	Atom a = XInternAtom(dpy, name, True);

	if(a != None) {
		printf(format, (unsigned long)a, name);
		putchar('\n');
	} else {
		fprintf(stderr, "%s:  no atom named \"%s\" on server \"%s\"\n",
			ProgramName, name, DisplayString(dpy));
	}
}

#define RangeLow  (1 << 0)
#define RangeHigh (1 << 1)

static int parse_range(char* range, long* lowp, long* highp) {
	char* dash;
	int   mask = 0;

	*lowp  = 1;
	*highp = 0;
	if(!range) /* NULL means default */
		return RangeLow;

	dash = strchr(range, '-');
	if(!dash) dash = strchr(range, ':');
	if(dash) {
		if(dash != range) /* low-[high] */
			*lowp = strtol(range, NULL, 10);
		mask |= RangeLow;
		dash++;
		if(*dash) { /* [low]-high */
			*highp = strtol(dash, NULL, 10);
			mask |= RangeHigh;
		}
	} else { /* number (low == high) */
		*lowp = *highp = strtol(range, NULL, 10);
		mask |= (RangeLow | RangeHigh);
	}

	return mask;
}

void do_range(Display* dpy, char* format, char* range) {
	int  mask;
	long low = 1, high = 0;

	mask = parse_range(range, &low, &high);
	list_atoms(dpy, format, mask, low, high);
}

static int catcher(Display* dpy, XErrorEvent* err) {
	if(err->request_code != X_GetAtomName) {
		XmuPrintDefaultErrorMessage(dpy, err, stderr);
	}
	return 0;
}

void list_atoms(Display* dpy, char* format, int mask, long low, long high) {
	XErrorHandler oldhandler = XSetErrorHandler(catcher);

	switch(mask) {
	case RangeHigh:
		low = 1;
		/* fall through */
	case(RangeLow | RangeHigh):
		for(; low <= high; low++) {
			char* s = XGetAtomName(dpy, (Atom)low);
			if(s) {
				printf(format, (unsigned long)low, s);
				putchar('\n');
				XFree(s);
			}
			if(low == high) break; /* avoid overflow at LONG_MAX */
		}
		break;

	default:
		low = 1;
		/* fall through */
	case RangeLow:
		for(;; low++) {
			char* s = XGetAtomName(dpy, (Atom)low);
			if(s) {
				printf(format, (unsigned long)low, s);
				putchar('\n');
				XFree(s);
			} else {
				break;
			}
			if(low == LONG_MAX) break;
		}
		break;
	}

	XSetErrorHandler(oldhandler);
}
