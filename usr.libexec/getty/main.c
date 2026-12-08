/*-
 * Copyright (c) 1980, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <sys/param.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <sys/utsname.h>

#include <ctype.h>
#include <ctype.h>
#include <fcntl.h>
#include <setjmp.h>
#include <stdio.h>
#include <termios.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include "gettytab.h"
#include "pathnames.h"
#include "extern.h"

/*
 * Set the amount of running time that getty should accumulate
 * before deciding that something is wrong and exit.
 */
#define GETTY_TIMEOUT 60 /* seconds */

/*
 * Default special characters, from 4.4BSD <sys/ttydefaults.h>;
 * Marc has no such header, so the values live here.  CBRK is
 * CEOL (unset).  Marc's termios has no VDSUSP, VREPRINT or
 * VDISCARD slots: the ds/rp/fl characters are kept in the dummy
 * cells below so init.c's tables keep their shape, and never
 * reach the tty.
 */
#define CEOF	 ((char)4) /* ^D */
#define CEOL	 ((char)0)
#define CERASE	 ((char)0177) /* DEL */
#define CINTR	 ((char)3)    /* ^C */
#define CKILL	 ((char)025)  /* ^U */
#define CQUIT	 ((char)034)  /* ^\ */
#define CSUSP	 ((char)032)  /* ^Z */
#define CDSUSP	 ((char)031)  /* ^Y */
#define CSTART	 ((char)021)  /* ^Q */
#define CSTOP	 ((char)023)  /* ^S */
#define CLNEXT	 ((char)026)  /* ^V */
#define CDISCARD ((char)017)  /* ^O */
#define CWERASE	 ((char)027)  /* ^W */
#define CREPRINT ((char)022)  /* ^R */
#define CBRK	 CEOL
#define CRPRNT	 CREPRINT
#define CFLUSH	 CDISCARD

struct termios tmode = {
    0,
    0,
    0,
    0,
    {
	CINTR,
	CQUIT,
	CERASE,
	CKILL,
	CEOF,
	0,
	1,
	CSTART,
	CSTOP,
	CBRK,
	CSUSP,
	CWERASE,
	CLNEXT,
	0,
	0,
	0,
    },
    0,
    0,
};
struct termios omode;

char dschar = CDSUSP;
char rpchar = CRPRNT;
char flchar = CFLUSH;

int crmod, digit, lower, upper;

char  hostname[MAXHOSTNAMELEN];
char  name[16];
char  dev[] = _PATH_DEV;
char  ttyn[32];
char* portselector(void);

#define OBUFSIZ	  128
#define TABBUFSIZ 512

char defent[TABBUFSIZ];
char tabent[TABBUFSIZ];

char* env[128];

char partab[] = {
    0001, 0201, 0201, 0001, 0201, 0001, 0001, 0201,
    0202, 0004, 0003, 0205, 0005, 0206, 0201, 0001,
    0201, 0001, 0001, 0201, 0001, 0201, 0201, 0001,
    0001, 0201, 0201, 0001, 0201, 0001, 0001, 0201,
    0200, 0000, 0000, 0200, 0000, 0200, 0200, 0000,
    0000, 0200, 0200, 0000, 0200, 0000, 0000, 0200,
    0000, 0200, 0200, 0000, 0200, 0000, 0000, 0200,
    0200, 0000, 0000, 0200, 0000, 0200, 0200, 0000,
    0200, 0000, 0000, 0200, 0000, 0200, 0200, 0000,
    0000, 0200, 0200, 0000, 0200, 0000, 0000, 0200,
    0000, 0200, 0200, 0000, 0200, 0000, 0000, 0200,
    0200, 0000, 0000, 0200, 0000, 0200, 0200, 0000,
    0000, 0200, 0200, 0000, 0200, 0000, 0000, 0200,
    0200, 0000, 0000, 0200, 0000, 0200, 0200, 0000,
    0200, 0000, 0000, 0200, 0000, 0200, 0200, 0000,
    0000, 0200, 0200, 0000, 0200, 0000, 0000, 0201};

#define ERASE tmode.c_cc[VERASE]
#define KILL  tmode.c_cc[VKILL]
#define EOT   tmode.c_cc[VEOF]

jmp_buf timeout;

struct utsname uts;

static void
dingdong(int signo) {

	alarm(0);
	signal(SIGALRM, SIG_DFL);
	longjmp(timeout, 1);
}

jmp_buf intrupt;

static void
interrupt(int signo) {

	signal(SIGINT, interrupt);
	longjmp(intrupt, 1);
}

/*
 * Action to take when getty is running too long.
 */
void timeoverrun(int signo) {

	syslog(LOG_ERR, "getty exiting due to excessive running time\n");
	exit(1);
}

static int  getname(void);
static void oflush(void);
static void prompt(void);
static void putchr(int);
static void putf(char*);
static void putpad(char*);
static void xputs(char*);

int main(int argc, char* argv[]) {
	extern char** environ;
	char*	      tname;
	int	      repcnt = 0;
	struct rlimit limit;

	signal(SIGINT, SIG_IGN);
	/*
		signal(SIGQUIT, SIG_DFL);
	*/
	openlog("getty", LOG_ODELAY | LOG_CONS, LOG_AUTH);
	gethostname(hostname, sizeof(hostname));
	if(hostname[0] == '\0')
		strcpy(hostname, "Amnesiac");

	/*
	 * Limit running time to deal with broken or dead lines.
	 */
	(void)signal(SIGXCPU, timeoverrun);
	limit.rlim_max = RLIM_INFINITY;
	limit.rlim_cur = GETTY_TIMEOUT;
	(void)setrlimit(RLIMIT_CPU, &limit);

	uname(&uts);

	/*
	 * The following is a work around for vhangup interactions
	 * which cause great problems getting window systems started.
	 * If the tty line is "-", we do the old style getty presuming
	 * that the file descriptors are already set up for us.
	 * J. Gettys - MIT Project Athena.
	 */
	if(argc <= 2 || strcmp(argv[2], "-") == 0)
		strcpy(ttyn, ttyname(0));
	else {
		int i;

		strcpy(ttyn, dev);
		strncat(ttyn, argv[2], sizeof(ttyn) - sizeof(dev));
		if(strcmp(argv[0], "+") != 0) {
			chown(ttyn, 0, 0);
			chmod(ttyn, 0600);
			/* TODO; revoke
			/*
			 * Delay the open so DTR stays down long enough to be detected.
			 */
			sleep(2);
			while((i = open(ttyn, O_RDWR)) == -1) {
				if(repcnt % 10 == 0) {
					syslog(LOG_ERR, "%s: %m", ttyn);
					closelog();
				}
				repcnt++;
				sleep(60);
			}
			login_tty(i);
		}
	}

	tcgetattr(0, &omode);
	tmode.c_ispeed = omode.c_ispeed;
	tmode.c_ospeed = omode.c_ospeed;

	gettable("default", defent);
	gendefaults();
	tname = "default";
	if(argc > 1)
		tname = argv[1];
	for(;;) {
		int off;

		gettable(tname, tabent);
		if(OPset || EPset || APset)
			APset++, OPset++, EPset++;
		setdefaults();
		off = 0;
		ioctl(0, TIOCFLUSH, &off);  /* clear out the crap */
		(void)fcntl(0, F_SETFL, 0); /* turn off non-blocking mode */
		if(IS)
			tmode.c_ispeed = speed(IS);
		else if(SP)
			tmode.c_ispeed = speed(SP);
		if(OS)
			tmode.c_ospeed = speed(OS);
		else if(SP)
			tmode.c_ospeed = speed(SP);
		setflags(0);
		setchars();
		tcsetattr(0, TCSANOW, &tmode);
		if(AB) {
			extern char* autobaud();

			tname = autobaud();
			continue;
		}
		if(PS) {
			tname = portselector();
			continue;
		}
		if(CL && *CL)
			putpad(CL);
		edithost(HE);
		if(IM && *IM)
			putf(IM);
		if(setjmp(timeout)) {
			tmode.c_ispeed = tmode.c_ospeed = 0;
			tcsetattr(0, TCSANOW, &tmode);
			exit(1);
		}
		if(TO) {
			signal(SIGALRM, dingdong);
			alarm(TO);
		}
		if(getname()) {
			int i;

			oflush();
			alarm(0);
			signal(SIGALRM, SIG_DFL);
			if(name[0] == '-') {
				xputs("user names may not start with '-'.");
				continue;
			}
			if(!(upper || lower || digit))
				continue;
			setflags(2);
			if(crmod || NL) {
				tmode.c_iflag |= ICRNL;
				tmode.c_oflag |= ONLCR;
			}
			/* LCASE has no termios equivalent... */
			tcsetattr(0, TCSANOW, &tmode);
			signal(SIGINT, SIG_DFL);
			for(i = 0; environ[i] != (char*)0; i++)
				env[i] = environ[i];
			makeenv(&env[i]);

			/*
			 * this is what login was doing anyway.
			 * soon we rewrite getty completely.
			 */
			set_ttydefaults(0);
			limit.rlim_max = RLIM_INFINITY;
			limit.rlim_cur = RLIM_INFINITY;
			(void)setrlimit(RLIMIT_CPU, &limit);
			/* TODO: execle */
			environ = env;
			execl(LO, "login", "-p", name, (char*)0);
			syslog(LOG_ERR, "%s: %m", LO);
			exit(1);
		}
		alarm(0);
		signal(SIGALRM, SIG_DFL);
		signal(SIGINT, SIG_IGN);
		if(NX && *NX)
			tname = NX;
	}
}

static int
getname(void) {
	int   c;
	char* np;
	char  cs;

	/*
	 * Interrupt may happen if we use CBREAK mode
	 */
	if(setjmp(intrupt)) {
		signal(SIGINT, SIG_IGN);
		return (0);
	}
	signal(SIGINT, interrupt);
	setflags(0);
	tcsetattr(0, TCSANOW, &tmode);
	setflags(1);
	prompt();
	if(PF > 0) {
		oflush();
		sleep(PF);
		PF = 0;
	}
	tcsetattr(0, TCSANOW, &tmode);
	crmod = digit = lower = upper = 0;
	np			      = name;
	for(;;) {
		oflush();
		if(read(STDIN_FILENO, &cs, 1) <= 0)
			exit(0);
		if((c = cs & 0177) == 0)
			return (0);
		if(c == EOT)
			exit(1);
		if(c == '\r' || c == '\n' || np >= &name[sizeof name]) {
			putf("\r\n");
			break;
		}
		if(islower(c))
			lower = 1;
		else if(isupper(c))
			upper = 1;
		else if(c == ERASE || c == '#' || c == '\b') {
			if(np > name) {
				np--;
				if(tmode.c_ospeed >= B1200)
					xputs("\b \b");
				else
					putchr(cs);
			}
			continue;
		} else if(c == KILL || c == '@') {
			putchr(cs);
			putchr('\r');
			if(tmode.c_ospeed < B1200)
				putchr('\n');
			/* this is the way they do it down under ... */
			else if(np > name)
				xputs("                                     \r");
			prompt();
			np = name;
			continue;
		} else if(isdigit(c))
			digit++;
		if(IG && (c <= ' ' || c > 0176))
			continue;
		*np++ = c;
		putchr(cs);
	}
	signal(SIGINT, SIG_IGN);
	*np = 0;
	if(c == '\r')
		crmod = 1;
	if(upper && !lower && !LC || UC)
		for(np = name; *np; np++)
			if(isupper(*np))
				*np = tolower(*np);
	return (1);
}

static void
putpad(char* s) {
	int pad = 0;
	int mspc10;

	if(isdigit(*s)) {
		while(isdigit(*s)) {
			pad *= 10;
			pad += *s++ - '0';
		}
		pad *= 10;
		if(*s == '.' && isdigit(s[1])) {
			pad += s[1] - '0';
			s += 2;
		}
	}

	xputs(s);
	/*
	 * If no delay needed, or output speed is
	 * not comprehensible, then don't try to delay.
	 */
	if(pad == 0)
		return;
	if(tmode.c_ospeed == 0)
		return;

	/*
	 * Round up by a half a character frame, and then do the delay.
	 * Too bad there are no user program accessible programmed delays.
	 * Transmitting pad characters slows many terminals down and also
	 * loads the system.
	 *
	 * Replaced with calculation since Marc stores speed in termios.
	 */
	mspc10 = 100000 / (int)tmode.c_ospeed;
	if(mspc10 == 0)
		return;
	pad += mspc10 / 2;
	for(pad /= mspc10; pad > 0; pad--)
		putchr(*PC);
}

static void
xputs(char* s) {
	while(*s)
		putchr(*s++);
}

char outbuf[OBUFSIZ];
int  obufcnt = 0;

static void
putchr(int cc) {
	char c;

	c = cc;
	if(!NP) {
		c |= partab[c & 0177] & 0200;
		if(OP)
			c ^= 0200;
	}
	if(!UB) {
		outbuf[obufcnt++] = c;
		if(obufcnt >= OBUFSIZ)
			oflush();
	} else
		write(STDOUT_FILENO, &c, 1);
}

static void
oflush(void) {
	if(obufcnt)
		write(STDOUT_FILENO, outbuf, obufcnt);
	obufcnt = 0;
}

static void
prompt(void) {

	putf(LM);
	if(CO)
		putchr('\n');
}

static void
putf(char* cp) {
	extern char editedhost[];
	time_t	    t;
	char *	    slash, db[100];

	while(*cp) {
		if(*cp != '%') {
			putchr(*cp++);
			continue;
		}
		switch(*++cp) {

		case 't':
			slash = strrchr(ttyn, '/');
			if(slash == (char*)0)
				xputs(ttyn);
			else
				xputs(&slash[1]);
			break;

		case 'h':
			xputs(editedhost);
			break;

		case 'm':
			xputs(uts.machine);
			break;

		case 's':
			xputs(uts.sysname);
			break;

		case 'd':
		{
			/*
			 * The Lite2 code ran strftime over the fixed
			 * format "%l:%M%P on %A, %d %B %Y"; Marc libc
			 * has no strftime, so expand that one format
			 * by hand.
			 */
			static char* days[] = {
			    "Sunday", "Monday", "Tuesday", "Wednesday",
			    "Thursday", "Friday", "Saturday"};
			static char* months[] = {
			    "January", "February", "March", "April",
			    "May", "June", "July", "August",
			    "September", "October", "November", "December"};
			struct tm* tm;
			int	   hour;

			(void)time(&t);
			tm   = localtime(&t);
			hour = tm->tm_hour % 12;
			if(hour == 0)
				hour = 12;
			(void)snprintf(db, sizeof(db),
				       "%2d:%02d%s on %s, %02d %s %d",
				       hour, tm->tm_min,
				       tm->tm_hour < 12 ? "am" : "pm",
				       days[tm->tm_wday], tm->tm_mday,
				       months[tm->tm_mon], tm->tm_year + 1900);
			xputs(db);
			break;
		}

		case '%':
			putchr('%');
			break;
		}
		cp++;
	}
}
