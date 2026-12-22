/*
 *	$XConsortium: resize.c,v 1.27 91/07/23 11:11:19 rws Exp $
 */

/*
 * Copyright 1987 by Digital Equipment Corporation, Maynard, Massachusetts.
 *
 *                         All Rights Reserved
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted,
 * provided that the above copyright notice appear in all copies and that
 * both that copyright notice and this permission notice appear in
 * supporting documentation, and that the name of Digital Equipment
 * Corporation not be used in advertising or publicity pertaining to
 * distribution of the software without specific, written prior permission.
 *
 *
 * DIGITAL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING
 * ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO EVENT SHALL
 * DIGITAL BE LIABLE FOR ANY SPECIAL, INDIRECT OR CONSEQUENTIAL DAMAGES OR
 * ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
 * WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
 * ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
 * SOFTWARE.
 */

/* resize.c */

#include <ctype.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <term.h>
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>

static int  checkdigits(char* str);
static void onintr(int sig);
static void readstring(FILE* fp, char* buf, char* str);
static void timeout(int sig);
static void Usage(void);

#define EMULATIONS 2
#define SUN	   1
#define TIMEOUT	   10
#define VT100	   0

#define SHELL_UNKNOWN 0
#define SHELL_C	      1
#define SHELL_BOURNE  2
struct {
	char* name;
	int   type;
} shell_list[] = {
    {"csh", SHELL_C}, /* vanilla cshell */
    {"tcsh", SHELL_C},
    {"jcsh", SHELL_C},
    {"sh", SHELL_BOURNE},    /* vanilla Bourne shell */
    {"ksh", SHELL_BOURNE},   /* Korn shell (from AT&T toolchest) */
    {"ksh-i", SHELL_BOURNE}, /* other name for latest Korn shell */
    {"bash", SHELL_BOURNE},  /* GNU Bourne again shell */
    {"jsh", SHELL_BOURNE},
    {NULL, SHELL_BOURNE} /* default (same as xterm's) */
};

char* emuname[EMULATIONS] = {
    "VT100",
    "Sun",
};
char* myname;
int   shell_type	  = SHELL_UNKNOWN;
char* getsize[EMULATIONS] = {
    "\0337\033[r\033[999;999H\033[6n",
    "\033[18t",
};
char* getwsize[EMULATIONS] = {
    /* size in pixels */
    0,
    "\033[14t",
};
char* restore[EMULATIONS] = {
    "\0338",
    0,
};
char* setname		  = "";
char* setsize[EMULATIONS] = {
    0,
    "\033[8;%s;%st",
};
static struct termios tioorig;
static int	      tio_saved;
char*		      size[EMULATIONS] = {
    "\033[%d;%dR",
    "\033[8;%d;%dt",
};
char	   sunname[] = "sunsize";
static int tty	     = -1;
FILE*	   ttyfp;
char*	   wsize[EMULATIONS] = {
	 0,
	 "\033[4;%d;%dt",
};

/*
   resets termcap string to reflect current screen size
 */
int main(int argc, char** argv) {
	char *	       ptr, *env;
	int	       emu = VT100;
	char*	       shell;
	struct passwd* pw;
	int	       i;
	int	       rows, cols;
	struct termios tio;
	char	       termcap[1024];
	char	       newtc[1024];
	char	       buf[BUFSIZ];
	struct winsize ws;
	int	       xpixel, ypixel;

	ptr = strrchr(myname = argv[0], '/');
	if(ptr)
		myname = ptr + 1;
	if(strcmp(myname, sunname) == 0)
		emu = SUN;
	for(argv++, argc--; argc > 0 && **argv == '-'; argv++, argc--) {
		switch((*argv)[1]) {
		case 's': /* Sun emulation */
			if(emu == SUN)
				Usage(); /* Never returns */
			emu = SUN;
			break;
		case 'u': /* Bourne (Unix) shell */
			shell_type = SHELL_BOURNE;
			break;
		case 'c': /* C shell */
			shell_type = SHELL_C;
			break;
		default:
			Usage(); /* Never returns */
		}
	}

	if(SHELL_UNKNOWN == shell_type) {
		/* Find out what kind of shell this user is running.
		 * This is the same algorithm that xterm uses.
		 */
		if(((ptr = getenv("SHELL")) == NULL || *ptr == 0) &&
		   (((pw = getpwuid(getuid())) == NULL) ||
		    *(ptr = pw->pw_shell) == 0))
			/* this is the same default that xterm uses */
			ptr = "/bin/sh";

		shell = strrchr(ptr, '/');
		if(shell)
			shell++;
		else
			shell = ptr;

		/* now that we know, what kind is it? */
		for(i = 0; shell_list[i].name; i++)
			if(!strcmp(shell_list[i].name, shell))
				break;
		shell_type = shell_list[i].type;
	}

	if(argc == 2) {
		if(!setsize[emu]) {
			fprintf(stderr,
				"%s: Can't set window size under %s emulation\n",
				myname, emuname[emu]);
			exit(1);
		}
		if(!checkdigits(argv[0]) || !checkdigits(argv[1]))
			Usage(); /* Never returns */
	} else if(argc != 0)
		Usage(); /* Never returns */

	if((ttyfp = fopen("/dev/tty", "r+")) == NULL) {
		fprintf(stderr, "%s:  can't open terminal %s\n",
			myname, "/dev/tty");
		exit(1);
	}
	tty = fileno(ttyfp);
	if(!(env = getenv("TERM")) || !*env) {
		env = "xterm";
		if(SHELL_BOURNE == shell_type)
			setname = "TERM=xterm;\nexport TERM;\n";
		else
			setname = "setenv TERM xterm;\n";
	}
	if(tgetent(termcap, env) <= 0) {
		fprintf(stderr, "%s: Can't get entry \"%s\"\n",
			myname, env);
		exit(1);
	}

	if(tcgetattr(tty, &tioorig) < 0) {
		fprintf(stderr, "%s: can't get terminal modes\n", myname);
		exit(1);
	}
	tio_saved = 1;
	tio	  = tioorig;
	tio.c_iflag &= ~ICRNL;
	tio.c_lflag &= ~(ICANON | ECHO);
	tio.c_cflag |= CS8;
	tio.c_cc[VMIN]	= 6;
	tio.c_cc[VTIME] = 1;
	signal(SIGINT, onintr);
	signal(SIGQUIT, onintr);
	signal(SIGTERM, onintr);
	if(tcsetattr(tty, TCSADRAIN, &tio) < 0) {
		fprintf(stderr, "%s: can't set terminal modes\n", myname);
		exit(1);
	}

	if(argc == 2) {
		sprintf(buf, setsize[emu], argv[0], argv[1]);
		write(tty, buf, strlen(buf));
	}
	write(tty, getsize[emu], strlen(getsize[emu]));
	readstring(ttyfp, buf, size[emu]);
	if(sscanf(buf, size[emu], &rows, &cols) != 2) {
		fprintf(stderr, "%s: Can't get rows and columns\r\n", myname);
		onintr(0);
	}
	if(restore[emu])
		write(tty, restore[emu], strlen(restore[emu]));
	/* finally, set the tty's window size */
	if(getwsize[emu]) {
		/* get the window size in pixels */
		write(tty, getwsize[emu], strlen(getwsize[emu]));
		readstring(ttyfp, buf, wsize[emu]);
		if(sscanf(buf, wsize[emu], &xpixel, &ypixel) != 2) {
			fprintf(stderr, "%s: Can't get window size\r\n", myname);
			onintr(0);
		}
		ws.ws_row    = rows;
		ws.ws_col    = cols;
		ws.ws_xpixel = xpixel;
		ws.ws_ypixel = ypixel;
		ioctl(tty, TIOCSWINSZ, &ws);
	} else if(ioctl(tty, TIOCGWINSZ, &ws) != -1) {
		/* we don't have any way of directly finding out
		   the current height & width of the window in pixels.  We try
		   our best by computing the font height and width from the "old"
		   struct winsize values, and multiplying by these ratios...*/
		if(ws.ws_col != 0)
			ws.ws_xpixel = cols * (ws.ws_xpixel / ws.ws_col);
		if(ws.ws_row != 0)
			ws.ws_ypixel = rows * (ws.ws_ypixel / ws.ws_row);
		ws.ws_row = rows;
		ws.ws_col = cols;
		ioctl(tty, TIOCSWINSZ, &ws);
	}

	tcsetattr(tty, TCSADRAIN, &tioorig);
	tio_saved = 0;
	signal(SIGINT, SIG_DFL);
	signal(SIGQUIT, SIG_DFL);
	signal(SIGTERM, SIG_DFL);

	/* update termcap string */
	/* first do columns */
	if((ptr = strstr(termcap, "co#")) == NULL) {
		fprintf(stderr, "%s: No `co#'\n", myname);
		exit(1);
	}

	i = ptr - termcap + 3;
	strncpy(newtc, termcap, i);
	sprintf(newtc + i, "%d", cols);
	ptr = strchr(ptr, ':');
	strcat(newtc, ptr);

	/* now do lines */
	if((ptr = strstr(newtc, "li#")) == NULL) {
		fprintf(stderr, "%s: No `li#'\n", myname);
		exit(1);
	}

	i = ptr - newtc + 3;
	strncpy(termcap, newtc, i);
	sprintf(termcap + i, "%d", rows);
	ptr = strchr(ptr, ':');
	strcat(termcap, ptr);

	if(SHELL_BOURNE == shell_type) {
		printf("%sTERMCAP='%s'\n", setname, termcap);
	} else { /* not Bourne shell */
		printf("set noglob;\n%ssetenv TERMCAP '%s';\nunset noglob;\n",
		       setname, termcap);
	}
	exit(0);
}

static int checkdigits(char* str) {
	while(*str) {
		if(!isdigit((unsigned char)*str))
			return (0);
		str++;
	}
	return (1);
}

static void readstring(FILE* fp, char* buf, char* str) {
	int last, c;

	signal(SIGALRM, timeout);
	alarm(TIMEOUT);
	if((c = getc(fp)) == 0233) { /* meta-escape, CSI */
		*buf++ = c = '\033';
		*buf++	   = '[';
	} else
		*buf++ = c;
	if(c != *str) {
		fprintf(stderr, "%s: unknown character, exiting.\r\n", myname);
		onintr(0);
	}
	last = str[strlen(str) - 1];
	while((*buf++ = getc(fp)) != last);
	alarm(0);
	*buf = 0;
}

static void Usage(void) {
	fprintf(stderr, strcmp(myname, sunname) == 0 ? "Usage: %s [rows cols]\n" : "Usage: %s [-u] [-c] [-s [rows cols]]\n", myname);
	exit(1);
}

static void timeout(int sig) {
	fprintf(stderr, "%s: Time out occurred\r\n", myname);
	onintr(sig);
}

/* ARGSUSED */
static void onintr(int sig) {
	if(tio_saved)
		tcsetattr(tty, TCSADRAIN, &tioorig);
	exit(1);
}
