/*
 * $XConsortium: xfd.c,v 1.31 91/07/18 14:13:24 rws Exp $
 *
 * Copyright 1989 Massachusetts Institute of Technology
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted, provided
 * that the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of M.I.T. not be used in advertising
 * or publicity pertaining to distribution of the software without specific,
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

#include <X11/Intrinsic.h>
#include <X11/StringDefs.h>
#include <X11/Xos.h>
#include <X11/Xatom.h>
#include <X11/Shell.h>
#include <X11/Xaw/Cardinals.h>
#include <X11/Xaw/Paned.h>
#include <X11/Xaw/Box.h>
#include <X11/Xaw/Form.h>
#include <X11/Xaw/Command.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fontgrid.h"

char* ProgramName;

static XrmOptionDescRec xfd_options[] = {
    {"-fn", "*grid.font", XrmoptionSepArg, (XPointer)NULL},
    {"-start", "*startChar", XrmoptionSepArg, (XPointer)NULL},
    {"-box", "*grid.boxChars", XrmoptionNoArg, (XPointer) "on"},
    {"-bc", "*grid.boxColor", XrmoptionSepArg, (XPointer)NULL},
    {"-center", "*grid.centerChars", XrmoptionNoArg, (XPointer) "on"},
    {"-rows", "*grid.cellRows", XrmoptionSepArg, (XPointer)NULL},
    {"-columns", "*grid.cellColumns", XrmoptionSepArg, (XPointer)NULL},
};

static void  do_quit(Widget w, XEvent* event, String* params,
		     Cardinal* num_params);
static void  do_next(Widget w, XEvent* event, String* params,
		     Cardinal* num_params);
static void  do_prev(Widget w, XEvent* event, String* params,
		     Cardinal* num_params);
static void  change_page(int page);
static void  set_button_state(void);
static char* get_font_name(Display* dpy, XFontStruct* fs);
static void  SelectChar(Widget w, XtPointer closure, XtPointer data);

static XtActionsRec xfd_actions[] = {
    {"Quit", do_quit},
    {"Prev", do_prev},
    {"Next", do_next},
};

static Atom wm_delete_window;

Widget quitButton, prevButton, nextButton;

#define DEF_SELECT_FORMAT  "character 0x%02x%02x (%u,%u) (%#o,%#o)"
#define DEF_METRICS_FORMAT "width %d; left %d, right %d; ascent %d, descent %d (font %d, %d)"
#define DEF_RANGE_FORMAT   "range:  0x%02x%02x (%u,%u) thru 0x%02x%02x (%u,%u)"
#define DEF_START_FORMAT   "upper left:  0x%04x (%d,%d)"
#define DEF_NOCHAR_FORMAT  "no such character 0x%02x%02x (%u,%u) (%#o,%#o)"

static struct _xfd_resources {
	char* select_format;
	char* metrics_format;
	char* range_format;
	char* start_format;
	char* nochar_format;
} xfd_resources;

#define Offset(field) XtOffsetOf(struct _xfd_resources, field)

static XtResource Resources[] = {
    {"selectFormat", "SelectFormat", XtRString, sizeof(char*),
     Offset(select_format), XtRString, (XtPointer)DEF_SELECT_FORMAT},
    {"metricsFormat", "MetricsFormat", XtRString, sizeof(char*),
     Offset(metrics_format), XtRString, (XtPointer)DEF_METRICS_FORMAT},
    {"rangeFormat", "RangeFormat", XtRString, sizeof(char*),
     Offset(range_format), XtRString, (XtPointer)DEF_RANGE_FORMAT},
    {"startFormat", "StartFormat", XtRString, sizeof(char*),
     Offset(start_format), XtRString, (XtPointer)DEF_START_FORMAT},
    {"nocharFormat", "NocharFormat", XtRString, sizeof(char*),
     Offset(nochar_format), XtRString, (XtPointer)DEF_NOCHAR_FORMAT},
};

#undef Offset

static void usage(void) {
	fprintf(stderr, "usage:  %s [-options ...] -fn font\n\n", ProgramName);
	fprintf(stderr, "where options include:\n");
	fprintf(stderr,
		"    -display dpy           X server to contact\n");
	fprintf(stderr,
		"    -geometry geom         size and location of window\n");
	fprintf(stderr,
		"    -start num             first character to show\n");
	fprintf(stderr,
		"    -box                   show a box around each character\n");
	fprintf(stderr,
		"    -center                center each character inside its grid\n");
	fprintf(stderr,
		"    -rows number           number of rows in grid\n");
	fprintf(stderr,
		"    -columns number        number of columns in grid\n");
	fprintf(stderr, "\n");
	exit(1);
}

static Widget selectLabel, metricsLabel, rangeLabel, startLabel, fontGrid;

static Boolean		 fontConversionFailed = False;
static XtErrorMsgHandler oldWarningHandler;
static void		 CatchFontConversionWarning(const char* name, const char* type,
						    const char* class,
						    const char* defaultp,
						    String* params, Cardinal* np);

int main(int argc, char** argv) {
	XtAppContext	     xtcontext;
	Widget		     toplevel, pane, toplabel, box, form;
	char		     buf[256];
	Arg		     av[10];
	Cardinal	     i;
	static XtCallbackRec cb[2] = {{SelectChar, NULL}, {NULL, NULL}};
	XFontStruct*	     fs	   = NULL;
	char*		     fontname;

	ProgramName = argv[0];

	toplevel = XtAppInitialize(&xtcontext, "Xfd",
				   xfd_options, XtNumber(xfd_options),
				   &argc, argv, NULL, NULL, 0);
	if(argc != 1) usage();
	XtAppAddActions(xtcontext, xfd_actions, XtNumber(xfd_actions));
	XtOverrideTranslations(toplevel, XtParseTranslationTable("<Message>WM_PROTOCOLS: Quit()"));

	XtGetApplicationResources(toplevel, (XtPointer)&xfd_resources, Resources,
				  XtNumber(Resources), NULL, ZERO);

	/* pane wrapping everything */
	pane = XtCreateManagedWidget("pane", panedWidgetClass, toplevel,
				     NULL, ZERO);

	/* font name */
	toplabel = XtCreateManagedWidget("fontname", labelWidgetClass, pane,
					 NULL, ZERO);

	/* button box */
	box	   = XtCreateManagedWidget("box", boxWidgetClass, pane, NULL, ZERO);
	quitButton = XtCreateManagedWidget("quit", commandWidgetClass, box,
					   NULL, ZERO);
	prevButton = XtCreateManagedWidget("prev", commandWidgetClass, box,
					   NULL, ZERO);
	nextButton = XtCreateManagedWidget("next", commandWidgetClass, box,
					   NULL, ZERO);

	/* and labels in which to put information */
	selectLabel = XtCreateManagedWidget("select", labelWidgetClass,
					    pane, NULL, ZERO);

	metricsLabel = XtCreateManagedWidget("metrics", labelWidgetClass,
					     pane, NULL, ZERO);

	rangeLabel = XtCreateManagedWidget("range", labelWidgetClass, pane,
					   NULL, ZERO);

	startLabel = XtCreateManagedWidget("start", labelWidgetClass, pane,
					   NULL, ZERO);

	/* form in which to draw */
	form = XtCreateManagedWidget("form", formWidgetClass, pane, NULL, ZERO);

	i = 0;
	XtSetArg(av[i], XtNtop, XtChainTop);
	i++;
	XtSetArg(av[i], XtNbottom, XtChainBottom);
	i++;
	XtSetArg(av[i], XtNleft, XtChainLeft);
	i++;
	XtSetArg(av[i], XtNright, XtChainRight);
	i++;
	XtSetArg(av[i], XtNcallback, cb);
	i++;

	oldWarningHandler = XtAppSetWarningMsgHandler(xtcontext,
						      CatchFontConversionWarning);

	fontGrid = XtCreateManagedWidget("grid", fontgridWidgetClass, form,
					 av, i);

	XtAppSetWarningMsgHandler(xtcontext, oldWarningHandler);

	/* set the label at the top to tell us which font this is */
	i = 0;
	XtSetArg(av[i], XtNfont, &fs);
	i++;
	XtGetValues(fontGrid, av, i);
	if(!fs || fontConversionFailed) {
		fprintf(stderr, "%s:  no font to display\n", ProgramName);
		exit(1);
	}
	fontname = get_font_name(XtDisplay(toplevel), fs);
	if(!fontname) fontname = "unknown font!";
	i = 0;
	XtSetArg(av[i], XtNlabel, fontname);
	i++;
	XtSetValues(toplabel, av, i);
	if(fontname != NULL && strcmp(fontname, "unknown font!") != 0)
		XFree(fontname);

	i = 0;
	XtSetArg(av[i], XtNlabel, buf);
	i++;
	snprintf(buf, sizeof(buf), xfd_resources.range_format,
		 fs->min_byte1, fs->min_char_or_byte2,
		 fs->min_byte1, fs->min_char_or_byte2,
		 fs->max_byte1, fs->max_char_or_byte2,
		 fs->max_byte1, fs->max_char_or_byte2);
	XtSetValues(rangeLabel, av, i);

	XtRealizeWidget(toplevel);

	wm_delete_window = XInternAtom(XtDisplay(toplevel), "WM_DELETE_WINDOW",
				       False);
	(void)XSetWMProtocols(XtDisplay(toplevel), XtWindow(toplevel),
			      &wm_delete_window, 1);

	change_page(0);
	XtAppMainLoop(xtcontext);
	return 0;
}

/*ARGSUSED*/
static void SelectChar(Widget w, XtPointer closure, XtPointer data) {
	FontGridCharRec* p  = (FontGridCharRec*)data;
	XFontStruct*	 fs = p->thefont;
	unsigned	 n  = ((((unsigned)p->thechar.byte1) << 8) |
		       ((unsigned)p->thechar.byte2));
	int		 direction, fontascent, fontdescent;
	XCharStruct	 metrics;
	char		 buf[256];
	Arg		 arg;
	(void)w;
	(void)closure;

	XtSetArg(arg, XtNlabel, buf);

	if((!fs->min_byte1 && !fs->max_byte1) ? (n < fs->min_char_or_byte2 || n > fs->max_char_or_byte2) : (p->thechar.byte1 < fs->min_byte1 || p->thechar.byte1 > fs->max_byte1 || p->thechar.byte2 < fs->min_char_or_byte2 || p->thechar.byte2 > fs->max_char_or_byte2)) {
		snprintf(buf, sizeof(buf), xfd_resources.nochar_format,
			 (unsigned)p->thechar.byte1, (unsigned)p->thechar.byte2,
			 (unsigned)p->thechar.byte1, (unsigned)p->thechar.byte2,
			 (unsigned)p->thechar.byte1, (unsigned)p->thechar.byte2);
		XtSetValues(selectLabel, &arg, ONE);
		buf[0] = '\0';
		XtSetValues(metricsLabel, &arg, ONE);
		return;
	}

	XTextExtents16(fs, &p->thechar, 1, &direction, &fontascent, &fontdescent,
		       &metrics);
	snprintf(buf, sizeof(buf), xfd_resources.select_format,
		 (unsigned)p->thechar.byte1, (unsigned)p->thechar.byte2,
		 (unsigned)p->thechar.byte1, (unsigned)p->thechar.byte2,
		 (unsigned)p->thechar.byte1, (unsigned)p->thechar.byte2);
	XtSetValues(selectLabel, &arg, ONE);

	snprintf(buf, sizeof(buf), xfd_resources.metrics_format,
		 metrics.width, metrics.lbearing, metrics.rbearing,
		 metrics.ascent, metrics.descent, fontascent, fontdescent);
	XtSetValues(metricsLabel, &arg, ONE);

	return;
}

/*ARGSUSED*/
static void do_quit(Widget w, XEvent* event, String* params,
		    Cardinal* num_params) {
	(void)w;
	(void)event;
	(void)params;
	(void)num_params;
	exit(0);
}

static void change_page(int page) {
	Dimension oldstart, newstart;
	int	  ncols, nrows;
	char	  buf[256];
	Arg	  arg;

	arg.name = XtNstartChar;
	GetFontGridCellDimensions(fontGrid, &oldstart, &ncols, &nrows);

	if(page) {
		long start = (long)oldstart +
			     ((long)ncols) * ((long)nrows) * ((long)page);

		if(start < 0) start = 0;
		arg.value = (XtArgVal)start;
		XtSetValues(fontGrid, &arg, ONE);
	}

	/* find out what it got set to */
	arg.value = (XtArgVal)&newstart;
	XtGetValues(fontGrid, &arg, ONE);

	/* if not paging, then initialize it, else only do it actually changed */
	if(!page || newstart != oldstart) {
		unsigned int row = (unsigned int)((newstart >> 8) & 0xff);
		unsigned int col = (unsigned int)(newstart & 0xff);

		XtSetArg(arg, XtNlabel, buf);
		snprintf(buf, sizeof(buf), xfd_resources.start_format, newstart, row, col);
		XtSetValues(startLabel, &arg, ONE);
	}

	set_button_state();

	return;
}

static void set_button_state(void) {
	Bool prevvalid, nextvalid;
	Arg  arg;

	GetPrevNextStates(fontGrid, &prevvalid, &nextvalid);
	arg.name  = XtNsensitive;
	arg.value = (XtArgVal)(prevvalid ? TRUE : FALSE);
	XtSetValues(prevButton, &arg, ONE);
	arg.value = (XtArgVal)(nextvalid ? TRUE : FALSE);
	XtSetValues(nextButton, &arg, ONE);
}

/* ARGSUSED */
static void do_prev(Widget w, XEvent* event, String* params,
		    Cardinal* num_params) {
	(void)w;
	(void)event;
	(void)params;
	(void)num_params;
	change_page(-1);
}

/* ARGSUSED */
static void do_next(Widget w, XEvent* event, String* params,
		    Cardinal* num_params) {
	(void)w;
	(void)event;
	(void)params;
	(void)num_params;
	change_page(1);
}

static char* get_font_name(Display* dpy, XFontStruct* fs) {
	XFontProp* fp;
	int	   i;
	Atom	   fontatom = XInternAtom(dpy, "FONT", False);

	for(i = 0, fp = fs->properties; i < fs->n_properties; i++, fp++) {
		if(fp->name == fontatom) {
			return (XGetAtomName(dpy, fp->card32));
		}
	}
	return NULL;
}

static void CatchFontConversionWarning(const char* name, const char* type,
				       const char* class,
				       const char* defaultp,
				       String* params, Cardinal* np) {
	if(np && *np > 1 && params && name && type && class &&
	   strcmp(name, "conversionError") == 0 &&
	   strcmp(type, "string") == 0 &&
	   strcmp(class, "XtToolkitError") == 0 &&
	   params[1] && strcmp(params[1], "FontStruct") == 0)
		fontConversionFailed = True;

	(*oldWarningHandler)(name, type, class, defaultp, params, np);
}
