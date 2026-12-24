/*
 * $XConsortium: xlsclients.c,v 1.6 90/12/18 15:01:56 gildea Exp $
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

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <ctype.h>
#include <X11/Xos.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/Xmu/WinUtil.h>

char* ProgramName;

static void usage(void);
void	    lookat(Display* dpy, Window root, Bool verbose, int maxcmdlen);
void	    print_client_properties(Display* dpy, Window w, Bool verbose,
				    int maxcmdlen);
void	    print_text_field(Display* dpy, char* s, XTextProperty* tp);
int	    print_quoted_word(char* s, int maxlen);
void	    unknown(Display* dpy, Atom actual_type, int actual_format);

static void usage(void) {
	fprintf(stderr,
		"usage:  %s  [-display dpy] [-m len] [-[a][l]]\n", ProgramName);
	exit(1);
}

int main(int argc, char** argv) {
	int	 i;
	char*	 displayname = NULL;
	Bool	 all_screens = False;
	Bool	 verbose     = False;
	Display* dpy;
	int	 maxcmdlen = 10000;

	ProgramName = argc > 0 ? argv[0] : "xlsclients";

	for(i = 1; i < argc; i++) {
		char* arg = argv[i];

		if(arg[0] == '-') {
			char* cp;

			switch(arg[1]) {
			case 'd': /* -display dpyname */
				if(++i >= argc) usage();
				displayname = argv[i];
				continue;
			case 'm': /* -max maxcmdlen */
				if(++i >= argc) usage();
				{
					long v = strtol(argv[i], NULL, 10);
					if(v < 0 || v > INT_MAX) usage();
					maxcmdlen = (int)v;
				}
				continue;
			}

			if(arg[1] == '\0') usage(); /* lone - */
			for(cp = &arg[1]; *cp; cp++) {
				switch(*cp) {
				case 'a': /* -all */
					all_screens = True;
					continue;
				case 'l': /* -long */
					verbose = True;
					continue;
				default:
					usage();
				}
			}
		} else {
			usage();
		}
	}

	dpy = XOpenDisplay(displayname);
	if(!dpy) {
		fprintf(stderr, "%s:  unable to open display \"%s\"\r\n",
			ProgramName, XDisplayName(displayname));
		exit(1);
	}

	if(all_screens) {
		for(i = 0; i < ScreenCount(dpy); i++) {
			lookat(dpy, RootWindow(dpy, i), verbose, maxcmdlen);
		}
	} else {
		lookat(dpy, DefaultRootWindow(dpy), verbose, maxcmdlen);
	}

	XCloseDisplay(dpy);
	exit(0);
}

void lookat(Display* dpy, Window root, Bool verbose, int maxcmdlen) {
	Window	     dummy, *children = NULL, client;
	unsigned int i, nchildren     = 0;

	/*
	 * clients are not allowed to stomp on the root and ICCCM doesn't yet
	 * say anything about window managers putting stuff there; but, try
	 * anyway.
	 */
	print_client_properties(dpy, root, verbose, maxcmdlen);

	/*
	 * then, get the list of windows
	 */
	if(!XQueryTree(dpy, root, &dummy, &dummy, &children, &nchildren)) {
		return;
	}

	for(i = 0; i < nchildren; i++) {
		client = XmuClientWindow(dpy, children[i]);
		if(client != None)
			print_client_properties(dpy, client, verbose, maxcmdlen);
	}
	if(children) XFree((char*)children);
}

static char* Nil = "(nil)";

void print_client_properties(Display* dpy, Window w, Bool verbose,
			     int maxcmdlen) {
	char**	      cliargv = NULL;
	int	      i, cliargc;
	XTextProperty nametp, machtp, tp;
	int	      charsleft = maxcmdlen;

	/*
	 * get the WM_MACHINE and WM_COMMAND list of strings
	 */
	if(!XGetWMClientMachine(dpy, w, &machtp)) {
		machtp.value	= NULL;
		machtp.encoding = None;
	}

	if(!XGetCommand(dpy, w, &cliargv, &cliargc)) {
		if(machtp.value) XFree((char*)machtp.value);
		return;
	}

	/*
	 * do header information
	 */
	if(verbose) {
		printf("Window 0x%lx:\n", (unsigned long)w);
		print_text_field(dpy, "  Machine:  ", &machtp);
		if(XGetWMName(dpy, w, &nametp)) {
			print_text_field(dpy, "  Name:  ", &nametp);
			if(nametp.value) XFree((char*)nametp.value);
		}
	} else {
		print_text_field(dpy, NULL, &machtp);
		putchar(' ');
		putchar(' ');
	}
	if(machtp.value) XFree((char*)machtp.value);

	if(verbose) {
		if(XGetWMIconName(dpy, w, &tp)) {
			print_text_field(dpy, "  Icon Name:  ", &tp);
			if(tp.value) XFree((char*)tp.value);
		}
	}

	/*
	 * do the command
	 */
	if(verbose) {
		printf("  Command:  ");
	}
	for(i = 0; i < cliargc && charsleft > 0;) {
		charsleft -= print_quoted_word(cliargv[i], charsleft);
		i++;
		if(i < cliargc && charsleft > 0) {
			putchar(' ');
			charsleft--;
		}
	}
	putchar('\n');
	XFreeStringList(cliargv);

	/*
	 * do trailer information
	 */
	if(verbose) {
		XClassHint clh;
		if(XGetClassHint(dpy, w, &clh)) {
			printf("  Instance/Class:  %s/%s",
			       clh.res_name ? clh.res_name : Nil,
			       clh.res_class ? clh.res_class : Nil);
			if(clh.res_name) XFree(clh.res_name);
			if(clh.res_class) XFree(clh.res_class);
			putchar('\n');
		}
	}
}

void print_text_field(Display* dpy, char* s, XTextProperty* tp) {
	if(s) printf("%s", s);
	if(tp->encoding == None || tp->format == 0) {
		printf("''");
	} else if(tp->encoding == XA_STRING && tp->format == 8) {
		if(tp->value)
			printf("%.*s", (int)tp->nitems, (char*)tp->value);
		else
			printf("%s", Nil);
	} else {
		unknown(dpy, tp->encoding, tp->format);
	}
	if(s) putchar('\n');
}

/* returns the number of characters printed */
int print_quoted_word(char* s, int maxlen) /* max chars we can print */
{
	char* cp;
	Bool  need_quote = False, in_quote = False;
	char  quote_char = '\'', other_quote = '"';
	int   charsprinted = 0;

	/*
	 * walk down seeing whether or not we need to quote
	 */
	for(cp = s; *cp; cp++) {

		if(!((isascii((unsigned char)*cp) &&
		      isalnum((unsigned char)*cp)) ||
		     (*cp == '-' || *cp == '_' || *cp == '.' || *cp == '+' ||
		      *cp == '/' || *cp == '=' || *cp == ':' || *cp == ','))) {
			need_quote = True;
			break;
		}
	}

	/*
	 * write out the string: if we hit a quote, then close any previous quote,
	 * emit the other quote, swap quotes and continue on.
	 */
	in_quote = need_quote;
	if(need_quote && maxlen > 0) {
		putchar(quote_char);
		charsprinted++;
		maxlen--;
	}
	for(cp = s; *cp && maxlen > 0; cp++) {
		if(*cp == quote_char) {
			if(in_quote && maxlen > 0) {
				putchar(quote_char);
				charsprinted++;
				maxlen--;
			}
			if(maxlen > 0) {
				putchar(other_quote);
				charsprinted++;
				maxlen--;
			}
			{
				char tmp    = other_quote;
				other_quote = quote_char;
				quote_char  = tmp;
			}
			in_quote = True;
		}
		if(maxlen <= 0) break;
		putchar(*cp);
		charsprinted++;
		maxlen--;
	}
	/* close the quote if we opened one and if we printed the whole string */
	if(in_quote && maxlen > 0) {
		putchar(quote_char);
		charsprinted++;
		maxlen--;
	}

	return charsprinted;
}

void unknown(Display* dpy, Atom actual_type, int actual_format) {
	char* s;

	printf("<unknown type ");
	if(actual_type == None) printf("None");
	else if((s = XGetAtomName(dpy, actual_type)) != NULL) {
		fputs(s, stdout);
		XFree(s);
	} else {
		fputs(Nil, stdout);
	}
	printf(" (%lu) or format %d>", (unsigned long)actual_type,
	       actual_format);
}
