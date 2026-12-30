/*
 * 				 W A R N I N G
 *
 * If you think you know what all of this code is doing, you are
 * probably very mistaken.  There be serious and nasty dragons here.
 *
 * This client is *not* to be taken as an example of how to write X
 * Toolkit applications.  It is in need of a substantial rewrite,
 * ideally to create a generic tty widget with several different parsing
 * widgets so that you can plug 'em together any way you want.  Don't
 * hold your breath, though....
 */

/***********************************************************
Copyright 1987, 1988 by Digital Equipment Corporation, Maynard,
Massachusetts, and the Massachusetts Institute of Technology,
Cambridge, Massachusetts.

			All Rights Reserved

Permission to use, copy, modify, and distribute this software and its
documentation for any purpose and without fee is hereby granted,
provided that the above copyright notice appear in all copies and that
both that copyright notice and this permission notice appear in
supporting documentation, and that the names of Digital or MIT not be
used in advertising or publicity pertaining to distribution of the
software without specific, written prior permission.

DIGITAL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL
DIGITAL BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.

******************************************************************/

/* main.c */

#include "ptyx.h"
#include "data.h"
#include "error.h"
#include "menu.h"
#include <X11/StringDefs.h>
#include <X11/Shell.h>
#include <X11/Xos.h>
#include <X11/cursorfont.h>
#include <X11/Xaw/SimpleMenu.h>

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <term.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <utmp.h>
#include <util.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>

int switchfb[] = {0, 2, 1, 3};

static void reapchild(int n);

static Bool added_utmp_entry = False;

static char** command_to_exec;

struct _xttymodes {
	char* name;
	int   len;
	int   set;
	char  value;
};

static int		 parse_tty_modes(char* s, struct _xttymodes* modelist);
static int		 override_tty_modes = 0;
static struct _xttymodes ttymodelist[]	    = {
	 {"intr", 4, 0, '\0'}, /* VINTR */
#define XTTYMODE_intr 0
    {"quit", 4, 0, '\0'}, /* VQUIT */
#define XTTYMODE_quit 1
    {"erase", 5, 0, '\0'}, /* VERASE */
#define XTTYMODE_erase 2
    {"kill", 4, 0, '\0'}, /* VKILL */
#define XTTYMODE_kill 3
    {"eof", 3, 0, '\0'}, /* VEOF */
#define XTTYMODE_eof 4
    {"eol", 3, 0, '\0'}, /* VEOL */
#define XTTYMODE_eol 5
    {"swtch", 5, 0, '\0'}, /* no termios equivalent */
#define XTTYMODE_swtch 6
    {"start", 5, 0, '\0'}, /* VSTART */
#define XTTYMODE_start 7
    {"stop", 4, 0, '\0'}, /* VSTOP */
#define XTTYMODE_stop 8
    {"brk", 3, 0, '\0'}, /* no termios equivalent */
#define XTTYMODE_brk 9
    {"susp", 4, 0, '\0'}, /* VSUSP */
#define XTTYMODE_susp 10
    {"dsusp", 5, 0, '\0'}, /* no termios equivalent */
#define XTTYMODE_dsusp 11
    {"rprnt", 5, 0, '\0'}, /* no termios equivalent */
#define XTTYMODE_rprnt 12
    {"flush", 5, 0, '\0'}, /* no termios equivalent */
#define XTTYMODE_flush 13
    {"weras", 5, 0, '\0'}, /* VWERASE */
#define XTTYMODE_weras 14
    {"lnext", 5, 0, '\0'}, /* VLNEXT */
#define XTTYMODE_lnext 15
    {NULL, 0, 0, '\0'}, /* end of data */
};

static int  inhibit;
static char passedPty[2]; /* name if pty if slave */

#ifdef TIOCCONS
static int Console;
#include <X11/Xmu/SysUtil.h> /* XmuGetHostname */
#define MIT_CONSOLE_LEN 12
#define MIT_CONSOLE	"MIT_CONSOLE_"
static char mit_console_name[255 + MIT_CONSOLE_LEN + 1] = MIT_CONSOLE;
static Atom mit_console;
#endif /* TIOCCONS */

char*	ProgramName;
Boolean sunFunctionKeys;

static struct _resource {
	char*	xterm_name;
	char*	icon_geometry;
	char*	title;
	char*	icon_name;
	char*	term_name;
	char*	tty_modes;
	Boolean utmpInhibit;
	Boolean sunFunctionKeys; /* %%% should be widget resource? */
	Boolean wait_for_map;
	Boolean useInsertMode;
} resource;

/* used by VT (charproc.c) */

#define offset(field) XtOffsetOf(struct _resource, field)

static XtResource application_resources[] = {
    {"name", "Name", XtRString, sizeof(char*),
     offset(xterm_name), XtRString, "xterm"},
    {"iconGeometry", "IconGeometry", XtRString, sizeof(char*),
     offset(icon_geometry), XtRString, (XtPointer)NULL},
    {XtNtitle, XtCTitle, XtRString, sizeof(char*),
     offset(title), XtRString, (XtPointer)NULL},
    {XtNiconName, XtCIconName, XtRString, sizeof(char*),
     offset(icon_name), XtRString, (XtPointer)NULL},
    {"termName", "TermName", XtRString, sizeof(char*),
     offset(term_name), XtRString, (XtPointer)NULL},
    {"ttyModes", "TtyModes", XtRString, sizeof(char*),
     offset(tty_modes), XtRString, (XtPointer)NULL},
    {"utmpInhibit", "UtmpInhibit", XtRBoolean, sizeof(Boolean),
     offset(utmpInhibit), XtRString, "false"},
    {"sunFunctionKeys", "SunFunctionKeys", XtRBoolean, sizeof(Boolean),
     offset(sunFunctionKeys), XtRString, "false"},
    {"waitForMap", "WaitForMap", XtRBoolean, sizeof(Boolean),
     offset(wait_for_map), XtRString, "false"},
    {"useInsertMode", "UseInsertMode", XtRBoolean, sizeof(Boolean),
     offset(useInsertMode), XtRString, "false"},
};
#undef offset

static char* fallback_resources[] = {
    "XTerm*ttyModes: erase ^H",
    "XTerm*SimpleMenu*menuLabel.vertSpace: 100",
    "XTerm*SimpleMenu*HorizontalMargins: 16",
    "XTerm*SimpleMenu*Sme.height: 16",
    "XTerm*SimpleMenu*Cursor: left_ptr",
    "XTerm*mainMenu.Label:  Main Options (no app-defaults)",
    "XTerm*vtMenu.Label:  VT Options (no app-defaults)",
    "XTerm*fontMenu.Label:  VT Fonts (no app-defaults)",
    "XTerm*tekMenu.Label:  Tek Options (no app-defaults)",
    NULL};

/* Command line options table.  Only resources are entered here...there is a
   pass over the remaining options after XrmParseCommand is let loose. */

static XrmOptionDescRec optionDescList[] = {
    {"-geometry", "*vt100.geometry", XrmoptionSepArg, (XtPointer)NULL},
    {"-132", "*c132", XrmoptionNoArg, (XtPointer) "on"},
    {"+132", "*c132", XrmoptionNoArg, (XtPointer) "off"},
    {"-ah", "*alwaysHighlight", XrmoptionNoArg, (XtPointer) "on"},
    {"+ah", "*alwaysHighlight", XrmoptionNoArg, (XtPointer) "off"},
    {"-b", "*internalBorder", XrmoptionSepArg, (XtPointer)NULL},
    {"-cb", "*cutToBeginningOfLine", XrmoptionNoArg, (XtPointer) "off"},
    {"+cb", "*cutToBeginningOfLine", XrmoptionNoArg, (XtPointer) "on"},
    {"-cc", "*charClass", XrmoptionSepArg, (XtPointer)NULL},
    {"-cn", "*cutNewline", XrmoptionNoArg, (XtPointer) "off"},
    {"+cn", "*cutNewline", XrmoptionNoArg, (XtPointer) "on"},
    {"-cr", "*cursorColor", XrmoptionSepArg, (XtPointer)NULL},
    {"-cu", "*curses", XrmoptionNoArg, (XtPointer) "on"},
    {"+cu", "*curses", XrmoptionNoArg, (XtPointer) "off"},
    {"-e", NULL, XrmoptionSkipLine, (XtPointer)NULL},
    {"-fb", "*boldFont", XrmoptionSepArg, (XtPointer)NULL},
    {"-j", "*jumpScroll", XrmoptionNoArg, (XtPointer) "on"},
    {"+j", "*jumpScroll", XrmoptionNoArg, (XtPointer) "off"},
    /* parse logging options anyway for compatibility */
    {"-l", "*logging", XrmoptionNoArg, (XtPointer) "on"},
    {"+l", "*logging", XrmoptionNoArg, (XtPointer) "off"},
    {"-lf", "*logFile", XrmoptionSepArg, (XtPointer)NULL},
    {"-ls", "*loginShell", XrmoptionNoArg, (XtPointer) "on"},
    {"+ls", "*loginShell", XrmoptionNoArg, (XtPointer) "off"},
    {"-mb", "*marginBell", XrmoptionNoArg, (XtPointer) "on"},
    {"+mb", "*marginBell", XrmoptionNoArg, (XtPointer) "off"},
    {"-mc", "*multiClickTime", XrmoptionSepArg, (XtPointer)NULL},
    {"-ms", "*pointerColor", XrmoptionSepArg, (XtPointer)NULL},
    {"-nb", "*nMarginBell", XrmoptionSepArg, (XtPointer)NULL},
    {"-rw", "*reverseWrap", XrmoptionNoArg, (XtPointer) "on"},
    {"+rw", "*reverseWrap", XrmoptionNoArg, (XtPointer) "off"},
    {"-aw", "*autoWrap", XrmoptionNoArg, (XtPointer) "on"},
    {"+aw", "*autoWrap", XrmoptionNoArg, (XtPointer) "off"},
    {"-s", "*multiScroll", XrmoptionNoArg, (XtPointer) "on"},
    {"+s", "*multiScroll", XrmoptionNoArg, (XtPointer) "off"},
    {"-sb", "*scrollBar", XrmoptionNoArg, (XtPointer) "on"},
    {"+sb", "*scrollBar", XrmoptionNoArg, (XtPointer) "off"},
    {"-sf", "*sunFunctionKeys", XrmoptionNoArg, (XtPointer) "on"},
    {"+sf", "*sunFunctionKeys", XrmoptionNoArg, (XtPointer) "off"},
    {"-si", "*scrollTtyOutput", XrmoptionNoArg, (XtPointer) "off"},
    {"+si", "*scrollTtyOutput", XrmoptionNoArg, (XtPointer) "on"},
    {"-sk", "*scrollKey", XrmoptionNoArg, (XtPointer) "on"},
    {"+sk", "*scrollKey", XrmoptionNoArg, (XtPointer) "off"},
    {"-sl", "*saveLines", XrmoptionSepArg, (XtPointer)NULL},
    {"-t", "*tekStartup", XrmoptionNoArg, (XtPointer) "on"},
    {"+t", "*tekStartup", XrmoptionNoArg, (XtPointer) "off"},
    {"-tm", "*ttyModes", XrmoptionSepArg, (XtPointer)NULL},
    {"-tn", "*termName", XrmoptionSepArg, (XtPointer)NULL},
    {"-ut", "*utmpInhibit", XrmoptionNoArg, (XtPointer) "on"},
    {"+ut", "*utmpInhibit", XrmoptionNoArg, (XtPointer) "off"},
    {"-im", "*useInsertMode", XrmoptionNoArg, (XtPointer) "on"},
    {"+im", "*useInsertMode", XrmoptionNoArg, (XtPointer) "off"},
    {"-vb", "*visualBell", XrmoptionNoArg, (XtPointer) "on"},
    {"+vb", "*visualBell", XrmoptionNoArg, (XtPointer) "off"},
    {"-wf", "*waitForMap", XrmoptionNoArg, (XtPointer) "on"},
    {"+wf", "*waitForMap", XrmoptionNoArg, (XtPointer) "off"},
    /* bogus old compatibility stuff for which there are
       standard XtAppInitialize options now */
    {"%", "*tekGeometry", XrmoptionStickyArg, (XtPointer)NULL},
    {"#", ".iconGeometry", XrmoptionStickyArg, (XtPointer)NULL},
    {"-T", "*title", XrmoptionSepArg, (XtPointer)NULL},
    {"-n", "*iconName", XrmoptionSepArg, (XtPointer)NULL},
    {"-r", "*reverseVideo", XrmoptionNoArg, (XtPointer) "on"},
    {"+r", "*reverseVideo", XrmoptionNoArg, (XtPointer) "off"},
    {"-rv", "*reverseVideo", XrmoptionNoArg, (XtPointer) "on"},
    {"+rv", "*reverseVideo", XrmoptionNoArg, (XtPointer) "off"},
    {"-w", ".borderWidth", XrmoptionSepArg, (XtPointer)NULL},
};

static struct _options {
	char* opt;
	char* desc;
} options[] = {
    {"-help", "print out this message"},
    {"-display displayname", "X server to contact"},
    {"-geometry geom", "size (in characters) and position"},
    {"-/+rv", "turn on/off reverse video"},
    {"-bg color", "background color"},
    {"-fg color", "foreground color"},
    {"-bd color", "border color"},
    {"-bw number", "border width in pixels"},
    {"-fn fontname", "normal text font"},
    {"-iconic", "start iconic"},
    {"-name string", "client instance, icon, and title strings"},
    {"-title string", "title string"},
    {"-xrm resourcestring", "additional resource specifications"},
    {"-/+132", "turn on/off column switch inhibiting"},
    {"-/+ah", "turn on/off always highlight"},
    {"-b number", "internal border in pixels"},
    {"-/+cb", "turn on/off cut-to-beginning-of-line inhibit"},
    {"-cc classrange", "specify additional character classes"},
    {"-/+cn", "turn on/off cut newline inhibit"},
    {"-cr color", "text cursor color"},
    {"-/+cu", "turn on/off curses emulation"},
    {"-fb fontname", "bold text font"},
    {"-/+im", "use insert mode for TERMCAP"},
    {"-/+j", "turn on/off jump scroll"},
#ifdef ALLOWLOGGING
    {"-/+l", "turn on/off logging"},
    {"-lf filename", "logging filename"},
#else
    {"-/+l", "turn on/off logging (not supported)"},
    {"-lf filename", "logging filename (not supported)"},
#endif
    {"-/+ls", "turn on/off login shell"},
    {"-/+mb", "turn on/off margin bell"},
    {"-mc milliseconds", "multiclick time in milliseconds"},
    {"-ms color", "pointer color"},
    {"-nb number", "margin bell in characters from right end"},
    {"-/+aw", "turn on/off auto wraparound"},
    {"-/+rw", "turn on/off reverse wraparound"},
    {"-/+s", "turn on/off multiscroll"},
    {"-/+sb", "turn on/off scrollbar"},
    {"-/+sf", "turn on/off Sun Function Key escape codes"},
    {"-/+si", "turn on/off scroll-on-tty-output inhibit"},
    {"-/+sk", "turn on/off scroll-on-keypress"},
    {"-sl number", "number of scrolled lines to save"},
    {"-/+t", "turn on/off Tek emulation window"},
    {"-tm string", "terminal mode keywords and characters"},
    {"-tn name", "TERM environment variable name"},
#ifdef UTMP
    {"-/+ut", "turn on/off utmp inhibit"},
#else
    {"-/+ut", "turn on/off utmp inhibit (not supported)"},
#endif
    {"-/+vb", "turn on/off visual bell"},
    {"-/+wf", "turn on/off wait for map before command exec"},
    {"-e command args ...", "command to execute"},
    {"%geom", "Tek window geometry"},
    {"#geom", "icon window geometry"},
    {"-T string", "title name for window"},
    {"-n string", "icon name for window"},
#ifdef TIOCCONS
    {"-C", "intercept console messages"},
#else
    {"-C", "intercept console messages (not supported)"},
#endif
    {"-Sxxd", "slave mode on \"ttyxx\", file descriptor \"d\""},
    {NULL, NULL}};

static char* message[] = {
    "Fonts must be fixed width and, if both normal and bold are specified, must",
    "have the same size.  If only a normal font is specified, it will be used for",
    "both normal and bold text (by doing overstriking).  The -e option, if given,",
    "must be appear at the end of the command line, otherwise the user's default",
    "shell will be started.  Options that start with a plus sign (+) restore the",
    "default.",
    NULL};

static void Syntax(char* badOption) {
	struct _options* opt;
	int		 col;

	fprintf(stderr, "%s:  bad command line option \"%s\"\r\n\n",
		ProgramName, badOption);

	fprintf(stderr, "usage:  %s", ProgramName);
	col = 8 + strlen(ProgramName);
	for(opt = options; opt->opt; opt++) {
		int len = 3 + strlen(opt->opt); /* space [ string ] */
		if(col + len > 79) {
			fprintf(stderr, "\r\n   "); /* 3 spaces */
			col = 3;
		}
		fprintf(stderr, " [%s]", opt->opt);
		col += len;
	}

	fprintf(stderr, "\r\n\nType %s -help for a full description.\r\n\n",
		ProgramName);
	exit(1);
}

static void Help(void) {
	struct _options* opt;
	char**		 cpp;

	fprintf(stderr, "usage:\n        %s [-options ...] [-e command args]\n\n",
		ProgramName);
	fprintf(stderr, "where options include:\n");
	for(opt = options; opt->opt; opt++) {
		fprintf(stderr, "    %-28s %s\n", opt->opt, opt->desc);
	}

	putc('\n', stderr);
	for(cpp = message; *cpp; cpp++) {
		fputs(*cpp, stderr);
		putc('\n', stderr);
	}
	putc('\n', stderr);

	exit(0);
}

#ifdef TIOCCONS
/* ARGSUSED */
static Boolean ConvertConsoleSelection(Widget w, Atom* selection, Atom* target, Atom* type, XtPointer* value, unsigned long* length, int* format) {
	/* we don't save console output, so can't offer it */
	return False;
}
#endif /* TIOCCONS */

extern WidgetClass xtermWidgetClass;

Arg ourTopLevelShellArgs[] = {
    {XtNallowShellResize, (XtArgVal)TRUE},
    {XtNinput, (XtArgVal)TRUE},
};
int number_ourTopLevelShellArgs = 2;

XtAppContext app_con;
Widget	     toplevel;
Bool	     waiting_for_initial_map;

/*
 * DeleteWindow(): Action proc to implement ICCCM delete_window.
 */
/* ARGSUSED */
void DeleteWindow(Widget w, XEvent* event, String* params, Cardinal* num_params) {
	if(w == toplevel)
		if(term->screen.Tshow)
			hide_vt_window();
		else
			do_hangup(w, NULL, NULL);
	else if(term->screen.Vshow)
		hide_tek_window();
	else
		do_hangup(w, NULL, NULL);
}

/* ARGSUSED */
void KeyboardMapping(Widget w, XEvent* event, String* params, Cardinal* num_params) {
	switch(event->type) {
	case MappingNotify:
		XRefreshKeyboardMapping(&event->xmapping);
		break;
	}
}

XtActionsRec actionProcs[] = {
    {"DeleteWindow", DeleteWindow},
    {"KeyboardMapping", KeyboardMapping},
};

Atom wm_delete_window;

int main(int argc, char** argv) {
	TScreen* screen;
	int	 pty;
	int	 Xsocket, mode;

	ProgramName = argv[0];

	/* Init the Toolkit. */
	toplevel = XtAppInitialize(&app_con, "XTerm",
				   optionDescList, XtNumber(optionDescList),
				   &argc, argv, fallback_resources, NULL, 0);

	XtGetApplicationResources(toplevel, (XtPointer)&resource,
				  application_resources,
				  XtNumber(application_resources), NULL, 0);

	waiting_for_initial_map = resource.wait_for_map;

	/*
	 * ICCCM delete_window.
	 */
	XtAppAddActions(app_con, actionProcs, XtNumber(actionProcs));

	/*
	 * fill in terminal modes
	 */
	if(resource.tty_modes) {
		int n = parse_tty_modes(resource.tty_modes, ttymodelist);
		if(n < 0) {
			fprintf(stderr, "%s:  bad tty modes \"%s\"\n",
				ProgramName, resource.tty_modes);
		} else if(n > 0) {
			override_tty_modes = 1;
		}
	}

	xterm_name	= resource.xterm_name;
	sunFunctionKeys = resource.sunFunctionKeys;
	if(strcmp(xterm_name, "-") == 0) xterm_name = "xterm";
	if(resource.icon_geometry != NULL) {
		int scr, junk;
		int ix, iy;
		Arg args[2];

		for(scr = 0; /* yyuucchh */
		    XtScreen(toplevel) != ScreenOfDisplay(XtDisplay(toplevel), scr);
		    scr++);

		args[0].name = XtNiconX;
		args[1].name = XtNiconY;
		XGeometry(XtDisplay(toplevel), scr, resource.icon_geometry, "",
			  0, 0, 0, 0, 0, &ix, &iy, &junk, &junk);
		args[0].value = (XtArgVal)ix;
		args[1].value = (XtArgVal)iy;
		XtSetValues(toplevel, args, 2);
	}

	XtSetValues(toplevel, ourTopLevelShellArgs,
		    number_ourTopLevelShellArgs);

	/* Parse the rest of the command line */
	for(argc--, argv++; argc > 0; argc--, argv++) {
		if(**argv != '-') Syntax(*argv);

		switch(argv[0][1]) {
		case 'h':
			Help();
			/* NOTREACHED */
		case 'C':
#ifdef TIOCCONS
		{
			struct stat sbuf;

			/* Must be owner and have read/write permission.
			   xdm cooperates to give the console the right user. */
			if(!stat("/dev/console", &sbuf) &&
			   (sbuf.st_uid == getuid()) &&
			   !access("/dev/console", R_OK | W_OK)) {
				Console = TRUE;
			} else
				Console = FALSE;
		}
#endif /* TIOCCONS */
			continue;
		case 'S':
			if(sscanf(*argv + 2, "%c%c%d", passedPty, passedPty + 1,
				  &am_slave) != 3)
				Syntax(*argv);
			continue;
#ifdef DEBUG
		case 'D':
			debug = TRUE;
			continue;
#endif /* DEBUG */
		case 'e':
			if(argc <= 1) Syntax(*argv);
			command_to_exec = ++argv;
			break;
		default:
			Syntax(*argv);
		}
		break;
	}

	XawSimpleMenuAddGlobalActions(app_con);
	XtRegisterGrabAction(HandlePopupMenu, True,
			     (ButtonPressMask | ButtonReleaseMask),
			     GrabModeAsync, GrabModeAsync);

	term = (XtermWidget)XtCreateManagedWidget(
	    "vt100", xtermWidgetClass, toplevel, NULL, 0);
	/* this causes the initialize method to be called */

	screen = &term->screen;

	if(screen->savelines < 0) screen->savelines = 0;

	term->flags = 0;
	if(!screen->jumpscroll) {
		term->flags |= SMOOTHSCROLL;
		update_jumpscroll();
	}
	if(term->misc.reverseWrap) {
		term->flags |= REVERSEWRAP;
		update_reversewrap();
	}
	if(term->misc.autoWrap) {
		term->flags |= WRAPAROUND;
		update_autowrap();
	}
	if(term->misc.re_verse) {
		term->flags |= REVERSE_VIDEO;
		update_reversevideo();
	}

	inhibit = 0;
#ifdef ALLOWLOGGING
	if(term->misc.logInhibit) inhibit |= I_LOG;
#endif
	if(term->misc.signalInhibit) inhibit |= I_SIGNAL;
	if(term->misc.tekInhibit) inhibit |= I_TEK;

	term->initflags = term->flags;

	if(term->misc.appcursorDefault) {
		term->keyboard.flags |= CURSOR_APL;
		update_appcursor();
	}

	if(term->misc.appkeypadDefault) {
		term->keyboard.flags |= KYPD_APL;
		update_appkeypad();
	}

	/*
	 * Set title and icon name if not specified
	 */

	if(command_to_exec) {
		Arg args[2];

		if(!resource.title) {
			if(command_to_exec) {
				resource.title = base_name(command_to_exec[0]);
			} /* else not reached */
		}

		if(!resource.icon_name)
			resource.icon_name = resource.title;
		XtSetArg(args[0], XtNtitle, resource.title);
		XtSetArg(args[1], XtNiconName, resource.icon_name);

		XtSetValues(toplevel, args, 2);
	}

	if(inhibit & I_TEK)
		screen->TekEmu = FALSE;

	if(screen->TekEmu && !TekInit())
		exit(ERROR_INIT);

#ifdef DEBUG
	if(debug) {
		int i;

		creat_as(getuid(), getgid(), "xterm.debug.log", 0666);
		i = open("xterm.debug.log", O_WRONLY | O_TRUNC, 0666);
		if(i >= 0) {
			dup2(i, 2);
			if(i > 2)
				close(i);
		}
	}
#endif /* DEBUG */

	/* open a terminal for client */
	get_terminal();
	spawn();
	/* Child process is out there, let's catch its termination */
	signal(SIGCHLD, reapchild);

	/* Realize procs have now been executed */

	Xsocket = ConnectionNumber(screen->display);
	pty	= screen->respond;

	if(am_slave) { /* Write window id so master end can read and use */
		char buf[80];

		buf[0] = '\0';
		sprintf(buf, "%lx\n",
			screen->TekEmu ? XtWindow(XtParent(tekWidget)) : XtWindow(XtParent(term)));
		write(pty, buf, strlen(buf));
	}

#ifdef ALLOWLOGGING
	if(term->misc.log_on) {
		StartLog(screen);
	}
#endif
	screen->inhibit = inhibit;

	if(0 > (mode = fcntl(pty, F_GETFL, 0)))
		Error(ERROR_FIONBIO);
	mode |= O_NONBLOCK;
	if(fcntl(pty, F_SETFL, mode))
		Error(ERROR_FIONBIO);

	pty_fd	  = pty;
	X_fd	  = Xsocket;
	max_plus1 = (pty < Xsocket) ? (1 + Xsocket) : (1 + pty);

#ifdef DEBUG
	if(debug) printf("debugging on\n");
#endif /* DEBUG */
	XSetErrorHandler(xerror);
	XSetIOErrorHandler(xioerror);
	for(;;) {
		if(screen->TekEmu) {
			TekRun();
		} else
			VTRun();
	}
}

char* base_name(char* name) {
	char* cp;

	cp = strrchr(name, '/');
	return (cp ? cp + 1 : name);
}

void get_terminal(void)
/*
 * sets up X and initializes the terminal structure except for term.buf.fildes.
 */
{
	TScreen* screen = &term->screen;

	screen->arrow = make_colored_cursor(XC_left_ptr,
					    screen->mousecolor,
					    screen->mousecolorback);
}

/*
 * The only difference in /etc/termcap between 4014 and 4015 is that
 * the latter has support for switching character sets.  We support the
 * 4015 protocol, but ignore the character switches.  Therefore, we
 * choose 4014 over 4015.
 *
 * Features of the 4014 over the 4012: larger (19") screen, 12-bit
 * graphics addressing (compatible with 4012 10-bit addressing),
 * special point plot mode, incremental plot mode (not implemented in
 * later Tektronix terminals), and 4 character sizes.
 * All of these are supported by xterm.
 */

static char* tekterm[] = {
    "tek4014",
    "tek4015", /* 4014 with APL character set support */
    "tek4012", /* 4010 with lower case */
    "tek4013", /* 4012 with APL character set support */
    "tek4010", /* small screen, upper-case only */
    "dumb",
    0};

/* The VT102 is a VT100 with the Advanced Video Option included standard.
 * It also adds Escape sequences for insert/delete character/line.
 * The VT220 adds 8-bit character sets, selective erase.
 * The VT320 adds a 25th status line, terminal state interrogation.
 * The VT420 has up to 48 lines on the screen.
 */

static char* vtterm[] = {
#ifdef USE_X11TERM
    "x11term", /* for people who want special term name */
#endif
    "xterm", /* the prefered name, should be fastest */
    "vt102",
    "vt100",
    "ansi",
    "dumb",
    0};

/* parent to child: window size once the window is first mapped */
static int pc_pipe[2] = {-1, -1};

void first_map_occurred(void) {
	int	 size[2];
	TScreen* screen = &term->screen;

	size[0] = screen->max_row;
	size[1] = screen->max_col;
	if(pc_pipe[1] >= 0) {
		write(pc_pipe[1], (char*)size, sizeof(size));
		close(pc_pipe[1]);
		pc_pipe[1] = -1;
	}
	waiting_for_initial_map = False;
}

static void default_termios(struct termios* tio) {
	int i;

	memset(tio, 0, sizeof(*tio));
	tio->c_iflag	   = ICRNL | IXON;
	tio->c_oflag	   = OPOST | ONLCR | TAB3;
	tio->c_cflag	   = CS8 | CREAD | HUPCL;
	tio->c_lflag	   = ISIG | ICANON | ECHO | ECHOE | ECHOK | IEXTEN;
	tio->c_cc[VINTR]   = CINTR;
	tio->c_cc[VQUIT]   = CQUIT;
	tio->c_cc[VERASE]  = CERASE;
	tio->c_cc[VKILL]   = CKILL;
	tio->c_cc[VEOF]	   = CEOF;
	tio->c_cc[VMIN]	   = CMIN;
	tio->c_cc[VSTART]  = CSTART;
	tio->c_cc[VSTOP]   = CSTOP;
	tio->c_cc[VSUSP]   = CSUSP;
	tio->c_cc[VWERASE] = CWERASE;
	tio->c_cc[VLNEXT]  = CLNEXT;
	cfsetspeed(tio, B9600);

	/* inherit control characters from the controlling terminal, if any */
	for(i = 0; i <= 2; i++) {
		struct termios deftio;

		if(tcgetattr(i, &deftio) == 0) {
			tio->c_cc[VINTR]   = deftio.c_cc[VINTR];
			tio->c_cc[VQUIT]   = deftio.c_cc[VQUIT];
			tio->c_cc[VERASE]  = deftio.c_cc[VERASE];
			tio->c_cc[VKILL]   = deftio.c_cc[VKILL];
			tio->c_cc[VEOF]	   = deftio.c_cc[VEOF];
			tio->c_cc[VEOL]	   = deftio.c_cc[VEOL];
			tio->c_cc[VSUSP]   = deftio.c_cc[VSUSP];
			tio->c_cc[VWERASE] = deftio.c_cc[VWERASE];
			tio->c_cc[VLNEXT]  = deftio.c_cc[VLNEXT];
			break;
		}
	}
}

void spawn(void)
/*
 * Inits pty and tty and forks a login process.
 * Does not close fd Xsocket.
 * If slave, the pty named in passedPty is already open for use
 */
{
	TScreen*       screen  = &term->screen;
	int	       Xsocket = ConnectionNumber(screen->display);
	int	       tty     = -1;
	struct termios tio;
	struct winsize ws;
	char	       termcap[1024];
	char	       newtc[1024];
	char *	       ptr, *shname, *shname_minus;
	char**	       envnew;
	int	       i, envsize;
	char	       buf[64];
	char*	       TermName = NULL;
	struct passwd* pw	= NULL;
	char	       ttyname_buf[64];

	screen->uid = getuid();
	screen->gid = getgid();

	/* so that TIOCSWINSZ doesn't block */
	signal(SIGTTOU, SIG_IGN);

	if(am_slave) {
		screen->respond = am_slave;
		if((ptr = ttyname(am_slave)) != NULL)
			ttydev = strdup(ptr);
		setgid(screen->gid);
		setuid(screen->uid);
	} else {
		default_termios(&tio);

		/* input: nl->nl, don't ignore cr, cr->nl */
		tio.c_iflag &= ~(INLCR | IGNCR);
		tio.c_iflag |= ICRNL;
		/* output: cr->cr, nl is not return, ln->cr/nl */
		tio.c_oflag &= ~(OCRNL | ONLRET);
		tio.c_oflag |= OPOST | ONLCR;
		/* enable signals, canonical processing, echo */
		tio.c_lflag |= ISIG | ICANON | ECHO;
		tio.c_cc[VEOL] = 0;
		tio.c_cc[VEOF] = CEOF;

#define TMODE(ind, var) \
	if(ttymodelist[ind].set) var = ttymodelist[ind].value;
		if(override_tty_modes) {
			TMODE(XTTYMODE_intr, tio.c_cc[VINTR]);
			TMODE(XTTYMODE_quit, tio.c_cc[VQUIT]);
			TMODE(XTTYMODE_erase, tio.c_cc[VERASE]);
			TMODE(XTTYMODE_kill, tio.c_cc[VKILL]);
			TMODE(XTTYMODE_eof, tio.c_cc[VEOF]);
			TMODE(XTTYMODE_eol, tio.c_cc[VEOL]);
			TMODE(XTTYMODE_start, tio.c_cc[VSTART]);
			TMODE(XTTYMODE_stop, tio.c_cc[VSTOP]);
			TMODE(XTTYMODE_susp, tio.c_cc[VSUSP]);
			TMODE(XTTYMODE_weras, tio.c_cc[VWERASE]);
			TMODE(XTTYMODE_lnext, tio.c_cc[VLNEXT]);
			/* swtch, brk, dsusp, rprnt and flush have no termios cc */
		}
#undef TMODE
	}

	/* avoid double MapWindow requests */
	XtSetMappedWhenManaged(screen->TekEmu ? XtParent(tekWidget) : XtParent(term), False);
	wm_delete_window = XInternAtom(XtDisplay(toplevel), "WM_DELETE_WINDOW",
				       False);
	if(!screen->TekEmu)
		VTInit(); /* realize now so know window size for tty driver */
#ifdef TIOCCONS
	if(Console) {
		/*
		 * Inform any running xconsole program
		 * that we are going to steal the console.
		 */
		XmuGetHostname(mit_console_name + MIT_CONSOLE_LEN, 255);
		mit_console = XInternAtom(screen->display, mit_console_name, False);
		/* the user told us to be the console, so we can use CurrentTime */
		XtOwnSelection(screen->TekEmu ? XtParent(tekWidget) : XtParent(term),
			       mit_console, CurrentTime,
			       ConvertConsoleSelection, NULL, NULL);
	}
#endif
	if(screen->TekEmu) {
		envnew = tekterm;
		ptr    = newtc;
	} else {
		envnew = vtterm;
		ptr    = termcap;
	}
	TermName = NULL;
	if(resource.term_name) {
		if(tgetent(ptr, resource.term_name) == 1) {
			TermName = resource.term_name;
			if(!screen->TekEmu)
				resize(screen, TermName, termcap, newtc);
		} else {
			fprintf(stderr, "%s:  invalid termcap entry \"%s\".\n",
				ProgramName, resource.term_name);
		}
	}
	if(!TermName) {
		while(*envnew != NULL) {
			if(tgetent(ptr, *envnew) == 1) {
				TermName = *envnew;
				if(!screen->TekEmu)
					resize(screen, TermName, termcap, newtc);
				break;
			}
			envnew++;
		}
		if(TermName == NULL) {
			fprintf(stderr, "%s:  unable to find usable termcap entry.\n",
				ProgramName);
			Exit(1);
		}
	}

	/* tell tty how big window is */
	if(screen->TekEmu) {
		ws.ws_row    = 38;
		ws.ws_col    = 81;
		ws.ws_xpixel = TFullWidth(screen);
		ws.ws_ypixel = TFullHeight(screen);
	} else {
		ws.ws_row    = screen->max_row + 1;
		ws.ws_col    = screen->max_col + 1;
		ws.ws_xpixel = FullWidth(screen);
		ws.ws_ypixel = FullHeight(screen);
	}

	if(!am_slave) {
		if(openpty(&screen->respond, &tty, ttyname_buf, &tio, &ws) < 0) {
			fprintf(stderr, "%s: no available ptys\n", xterm_name);
			exit(ERROR_PTYS);
		}
		ttydev = strdup(ttyname_buf);
		if(waiting_for_initial_map && pipe(pc_pipe) < 0)
			SysError(ERROR_FORK);
		if((screen->pid = fork()) == -1)
			SysError(ERROR_FORK);

		if(screen->pid == 0) {
			/* now in child process */
			extern char** environ;
			struct utmp   utmp;

			close(Xsocket);
			close(screen->respond);
			if(pc_pipe[1] >= 0)
				close(pc_pipe[1]);

			if(login_tty(tty) < 0)
				exit(ERROR_OPDEVTTY);

#ifdef TIOCCONS
			if(Console) {
				int on = 1;
				if(ioctl(0, TIOCCONS, (char*)&on) == -1)
					fprintf(stderr, "%s: cannot open console\n", xterm_name);
			}
#endif

			signal(SIGCHLD, SIG_DFL);
			signal(SIGHUP, SIG_IGN);
			signal(SIGINT, SIG_DFL);
			signal(SIGQUIT, SIG_DFL);
			signal(SIGTERM, SIG_DFL);

			/* copy the environment before Setenv()ing */
			for(i = 0; environ[i] != NULL; i++);
			envsize = 1;  /* (NULL terminating entry) */
			envsize += 3; /* TERM, WINDOWID, DISPLAY */
			envsize += 1; /* TERMCAP */
			envsize += 3; /* LOGNAME, HOME, SHELL */
			envnew = (char**)calloc((unsigned)i + envsize, sizeof(char*));
			bcopy((char*)environ, (char*)envnew, i * sizeof(char*));
			environ = envnew;
			Setenv("TERM=", TermName);
			if(!TermName)
				*newtc = 0;

			sprintf(buf, "%lu", screen->TekEmu ? (unsigned long)XtWindow(XtParent(tekWidget)) : (unsigned long)XtWindow(XtParent(term)));
			Setenv("WINDOWID=", buf);
			Setenv("DISPLAY=", XDisplayString(screen->display));

			pw = getpwuid(screen->uid);
			if(pw && pw->pw_name) {
				Setenv("LOGNAME=", pw->pw_name);
				if(!getenv("HOME"))
					Setenv("HOME=", pw->pw_dir);
				if(!getenv("SHELL"))
					Setenv("SHELL=", pw->pw_shell);
			}

			if(pw && !resource.utmpInhibit) {
				memset(&utmp, 0, sizeof(utmp));
				strncpy(utmp.ut_line, ttydev + strlen("/dev/"),
					sizeof(utmp.ut_line) - 1);
				strncpy(utmp.ut_name, pw->pw_name, sizeof(utmp.ut_name) - 1);
				strncpy(utmp.ut_host, XDisplayString(screen->display),
					sizeof(utmp.ut_host) - 1);
				time(&utmp.ut_time);
				login(&utmp);
			}

			setgid(screen->gid);
			if(geteuid() == 0 && pw)
				initgroups(pw->pw_name, pw->pw_gid);
			setuid(screen->uid);

			if(waiting_for_initial_map) {
				int size[2];

				i = read(pc_pipe[0], (char*)size, sizeof(size));
				if(i != sizeof(size))
					exit(ERROR_PTY_EXEC);
				if(size[0] > 0 && size[1] > 0) {
					screen->max_row = size[0];
					screen->max_col = size[1];
					if(screen->TekEmu) {
						ws.ws_row    = 38;
						ws.ws_col    = 81;
						ws.ws_xpixel = TFullWidth(screen);
						ws.ws_ypixel = TFullHeight(screen);
					} else {
						ws.ws_row    = screen->max_row + 1;
						ws.ws_col    = screen->max_col + 1;
						ws.ws_xpixel = FullWidth(screen);
						ws.ws_ypixel = FullHeight(screen);
					}
				}
			}
			if(pc_pipe[0] >= 0)
				close(pc_pipe[0]);

			if(!screen->TekEmu) {
				strcpy(termcap, newtc);
				resize(screen, TermName, termcap, newtc);
			}
			if(term->misc.titeInhibit) {
				remove_termcap_entry(newtc, ":ti=");
				remove_termcap_entry(newtc, ":te=");
			}
			/* work around broken termcap entries */
			if(resource.useInsertMode) {
				remove_termcap_entry(newtc, ":ic=");
				remove_termcap_entry(newtc, ":im=");
				remove_termcap_entry(newtc, ":ei=");
				remove_termcap_entry(newtc, ":mi");
				strcat(newtc, ":im=\\E[4h:ei=\\E[4l:mi:");
			}
			Setenv("TERMCAP=", newtc);

			ioctl(0, TIOCSWINSZ, (char*)&ws);

			signal(SIGHUP, SIG_DFL);
			if(command_to_exec) {
				execvp(*command_to_exec, command_to_exec);
				fprintf(stderr, "%s: Can't execvp %s\n", xterm_name,
					*command_to_exec);
			}

			if(((ptr = getenv("SHELL")) == NULL || *ptr == 0) &&
			   ((pw == NULL && (pw = getpwuid(screen->uid)) == NULL) ||
			    *(ptr = pw->pw_shell) == 0))
				ptr = "/bin/sh";
			if((shname = strrchr(ptr, '/')) != NULL)
				shname++;
			else
				shname = ptr;
			shname_minus = malloc(strlen(shname) + 2);
			strcpy(shname_minus, "-");
			strcat(shname_minus, shname);
			execlp(ptr, term->misc.login_shell ? shname_minus : shname,
			       (char*)NULL);

			/* Exec failed. */
			fprintf(stderr, "%s: Could not exec %s!\n", xterm_name, ptr);
			sleep(5);
			exit(ERROR_EXEC);
		} /* end if in child after fork */

		/* parent */
		close(tty);
		if(pc_pipe[0] >= 0) {
			close(pc_pipe[0]);
			pc_pipe[0] = -1;
		}
		added_utmp_entry = !resource.utmpInhibit;
	} /* end if no slave */

	/*
	 * still in parent (xterm process)
	 */
	signal(SIGHUP, SIG_IGN);
	signal(SIGINT, Exit);
	signal(SIGQUIT, Exit);
	signal(SIGTERM, Exit);
	signal(SIGPIPE, Exit);
}

void Exit(int n) {
	int pty = term->screen.respond;

	if(!resource.utmpInhibit && added_utmp_entry && !am_slave && ttydev)
		logout(ttydev + strlen("/dev/"));
	close(pty); /* close explicitly to avoid race with slave side */
#ifdef ALLOWLOGGING
	if(term->screen.logging)
		CloseLog(&term->screen);
#endif
	exit(n);
}

/* ARGSUSED */
void resize(TScreen* screen, char* TermName, char* oldtc, char* newtc) {
	char *ptr1, *ptr2;
	int   i;
	int   li_first = 0;
	char* temp;

	if((ptr1 = strindex(oldtc, "co#")) == NULL) {
		strcat(oldtc, "co#80:");
		ptr1 = strindex(oldtc, "co#");
	}
	if((ptr2 = strindex(oldtc, "li#")) == NULL) {
		strcat(oldtc, "li#24:");
		ptr2 = strindex(oldtc, "li#");
	}
	if(ptr1 > ptr2) {
		li_first++;
		temp = ptr1;
		ptr1 = ptr2;
		ptr2 = temp;
	}
	ptr1 += 3;
	ptr2 += 3;
	strncpy(newtc, oldtc, i = ptr1 - oldtc);
	newtc += i;
	sprintf(newtc, "%d", li_first ? screen->max_row + 1 : screen->max_col + 1);
	newtc += strlen(newtc);
	ptr1 = strchr(ptr1, ':');
	strncpy(newtc, ptr1, i = ptr2 - ptr1);
	newtc += i;
	sprintf(newtc, "%d", li_first ? screen->max_col + 1 : screen->max_row + 1);
	ptr2 = strchr(ptr2, ':');
	strcat(newtc, ptr2);
}

/*
 * Does a non-blocking wait for a child process.  If the system
 * doesn't support non-blocking wait, do nothing.
 * Returns the pid of the child, or 0 or -1 if none or error.
 */
int nonblocking_wait(void) {
	return waitpid(-1, NULL, WNOHANG);
}

/* ARGSUSED */
static void reapchild(int n) {
	int pid;

	pid = wait(NULL);

	do {
		if(pid == term->screen.pid) {
#ifdef DEBUG
			if(debug) fputs("Exiting\n", stderr);
#endif
			Cleanup(0);
		}
	} while((pid = nonblocking_wait()) > 0);

	return;
}

/* VARARGS1 */
void consolepr(char* fmt, ...) {
	va_list ap;
	int	oerrno = errno;
	int	f;
	char	buf[BUFSIZ];

	strcpy(buf, "xterm: ");
	va_start(ap, fmt);
	vsprintf(buf + strlen(buf), fmt, ap);
	va_end(ap);
	strcat(buf, ": ");
	strcat(buf, SysErrorMsg(oerrno));
	strcat(buf, "\n");
	f = open("/dev/console", O_WRONLY);
	if(f >= 0) {
		write(f, buf, strlen(buf));
		close(f);
	}
	if((f = open("/dev/tty", O_RDWR)) >= 0) {
		ioctl(f, TIOCNOTTY, (char*)NULL);
		close(f);
	}
}

void remove_termcap_entry(char* buf, char* str) {
	char* strinbuf;

	strinbuf = strindex(buf, str);
	if(strinbuf) {
		char* colonPtr = strchr(strinbuf + 1, ':');
		if(colonPtr) {
			while(*colonPtr) {
				*strinbuf++ = *colonPtr++; /* copy down */
			}
			*strinbuf = '\0';
		} else {
			strinbuf[1] = '\0';
		}
	}
	return;
}

/*
 * parse_tty_modes accepts lines of the following form:
 *
 *         [SETTING] ...
 *
 * where setting consists of the words in the modelist followed by a character
 * or ^char.
 */
static int parse_tty_modes(char* s, struct _xttymodes* modelist) {
	struct _xttymodes* mp;
	int		   c;
	int		   count = 0;

	while(1) {
		while(*s && isascii(*s) && isspace(*s)) s++;
		if(!*s) return count;

		for(mp = modelist; mp->name; mp++) {
			if(strncmp(s, mp->name, mp->len) == 0) break;
		}
		if(!mp->name) return -1;

		s += mp->len;
		while(*s && isascii(*s) && isspace(*s)) s++;
		if(!*s) return -1;

		if(*s == '^') {
			s++;
			c = ((*s == '?') ? 0177 : *s & 31); /* keep control bits */
		} else {
			c = *s;
		}
		mp->value = c;
		mp->set	  = 1;
		count++;
		s++;
	}
}

int GetBytesAvailable(int fd) {
	int arg = 0;

	ioctl(fd, FIONREAD, (char*)&arg);
	return arg;
}

int kill_process_group(int pid, int sig) {
	return kill(-pid, sig);
}
