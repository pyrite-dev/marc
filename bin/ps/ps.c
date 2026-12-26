/*-
 * Copyright (c) 1990, 1993, 1994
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

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/procinfo.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "ps.h"

KINFO*	       kinfo;
struct varent *vhead, *vtail;

int    eval;	  /* exit value */
int    termwidth; /* width of screen (0 == infinity) */
int    totwidth;  /* calculated width of requested variables */
time_t now;

enum sort {
	DEFAULT,
	SORTMEM,
	SORTCPU
} sortby = DEFAULT;

static char dfmt[] = "pid tt state time command";
static char jfmt[] = "user pid ppid pgid sess state tt time command";
static char lfmt[] = "uid pid ppid %cpu nice vsz rss state tt time command";
static char o1[]   = "pid";
static char o2[]   = "tt state time command";
static char ufmt[] = "user pid %cpu vsz rss tt state start time command";
static char vfmt[] = "pid state time vsz rss %cpu command";

static char* kludge_oldps_options(char* s);
static int   pscomp(const void* a, const void* b);
static void  scanvars(void);
static void  usage(void);

int main(int argc, char** argv) {
	struct varent* vent;
	struct winsize ws;
	char	       ttynamebuf[64];
	const char*    ttyarg;
	pid_t	       pid;
	uid_t	       uid;
	int	       all, ch, fmt, i, lineno, nentries;
	int	       prtheader, wflag, xflg;

	if((ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 && ioctl(STDERR_FILENO, TIOCGWINSZ, &ws) == -1 &&
	    ioctl(STDIN_FILENO, TIOCGWINSZ, &ws) == -1) ||
	   ws.ws_col == 0) {
		termwidth = 79;
	} else {
		termwidth = ws.ws_col - 1;
	}

	if(argc > 1) argv[1] = kludge_oldps_options(argv[1]);

	all = fmt = prtheader = wflag = xflg = 0;
	pid				     = -1;
	uid				     = (uid_t)-1;
	ttyarg				     = NULL;
	while((ch = getopt(argc, argv, "ahjlmO:o:p:rTt:uvwxL")) != -1) {
		switch(ch) {
		case 'a':
			all = 1;
			break;
		case 'h':
			prtheader = ws.ws_row > 5 ? ws.ws_row : 22;
			break;
		case 'j':
			parsefmt(jfmt);
			fmt = 1;
			break;
		case 'l':
			parsefmt(lfmt);
			fmt = 1;
			break;
		case 'm':
			sortby = SORTMEM;
			break;
		case 'O':
			parsefmt(o1);
			parsefmt(optarg);
			parsefmt(o2);
			fmt = 1;
			break;
		case 'o':
			parsefmt(optarg);
			fmt = 1;
			break;
		case 'p':
			pid  = atol(optarg);
			xflg = 1;
			break;
		case 'r':
			sortby = SORTCPU;
			break;
		case 'T':
		{
			char* name;
			char* slash;

			name = ttyname(STDIN_FILENO);
			if(name == NULL) errx(1, "stdin: not a terminal");
			slash = strrchr(name, '/');
			snprintf(ttynamebuf, sizeof(ttynamebuf), "%s", slash != NULL ? slash + 1 : name);
			ttyarg = ttynamebuf;
			break;
		}
		case 't':
			ttyarg = optarg;
			if(strncmp(ttyarg, "/dev/", 5) == 0) ttyarg += 5;
			break;
		case 'u':
			parsefmt(ufmt);
			sortby = SORTCPU;
			fmt    = 1;
			break;
		case 'v':
			parsefmt(vfmt);
			sortby = SORTMEM;
			fmt    = 1;
			break;
		case 'w':
			if(wflag) {
				termwidth = UNLIMITED;
			} else if(termwidth < 131) {
				termwidth = 131;
			}
			wflag++;
			break;
		case 'x':
			xflg = 1;
			break;
		case 'L':
			showkey();
			exit(0);
		case '?':
		default:
			usage();
		}
	}
	argc -= optind;
	argv += optind;
	if(argc > 0) usage();

	if(!fmt) parsefmt(dfmt);
	if(!all && ttyarg == NULL && pid == -1) uid = getuid();

	scanvars();

	{
		int alloc;

		if(getprocents(NULL, 0, &nentries) != 0) err(1, "getprocents");
		for(;;) {
			alloc = nentries > 0 ? nentries : 1;
			kinfo = malloc(sizeof(*kinfo) * alloc);
			if(kinfo == NULL) err(1, NULL);
			if(getprocents(kinfo, alloc, &nentries) != 0) err(1, "getprocents");
			if(nentries <= alloc) break;
			free(kinfo);
		}
	}
	now = time(NULL);

	printheader();
	if(nentries == 0) exit(0);

	qsort(kinfo, nentries, sizeof(KINFO), pscomp);

	for(i = lineno = 0; i < nentries; i++) {
		if(pid != -1 && kinfo[i].pid != pid) continue;
		if(uid != (uid_t)-1 && kinfo[i].ruid != uid && kinfo[i].euid != uid) continue;
		if(ttyarg != NULL && strcmp(kinfo[i].tty_name, ttyarg) != 0) continue;
		if(xflg == 0 && ttyarg == NULL && kinfo[i].tty_name[0] == '\0') continue;
		for(vent = vhead; vent; vent = vent->next) {
			(vent->var->oproc)(&kinfo[i], vent);
			if(vent->next != NULL) putchar(' ');
		}
		putchar('\n');
		if(prtheader && lineno++ == prtheader - 4) {
			putchar('\n');
			printheader();
			lineno = 0;
		}
	}
	exit(eval);
}

static void scanvars(void) {
	struct varent* vent;
	VAR*	       v;
	int	       i;

	for(vent = vhead; vent; vent = vent->next) {
		v = vent->var;
		i = strlen(v->header);
		if(v->width < i) v->width = i;
		totwidth += v->width + 1; /* +1 for space */
	}
	totwidth--;
}

static int pscomp(const void* a, const void* b) {
	int    i;
	double d;

	if(sortby == SORTCPU) {
		d = getpcpu((KINFO*)b) - getpcpu((KINFO*)a);
		if(d > 0) return 1;
		if(d < 0) return -1;
	} else if(sortby == SORTMEM) {
		if(((KINFO*)b)->vsz != ((KINFO*)a)->vsz) return ((KINFO*)b)->vsz > ((KINFO*)a)->vsz ? 1 : -1;
	}
	i = strcmp(((KINFO*)a)->tty_name, ((KINFO*)b)->tty_name);
	if(i == 0) i = ((KINFO*)a)->pid - ((KINFO*)b)->pid;
	return i;
}

/*
 * ICK (all for getopt), would rather hide the ugliness
 * here than taint the main code.
 *
 *  ps foo -> ps -foo
 *  ps 34 -> ps -p34
 */
static char* kludge_oldps_options(char* s) {
	size_t len;
	char*  newopts;
	char*  ns;
	char*  cp;

	len = strlen(s);
	if((newopts = ns = malloc(len + 2)) == NULL) err(1, NULL);
	if(*s != '-') *ns++ = '-';
	cp = s + len - 1;
	if(*cp == 't' && *s != '-') {
		*cp = 'T';
	} else {
		while(cp >= s && isdigit(*cp)) --cp;
	}
	cp++;
	memmove(ns, s, (size_t)(cp - s));
	ns += cp - s;
	if(isdigit(*cp) && (cp == s || (cp[-1] != 't' && cp[-1] != 'p' && (cp - 1 == s || cp[-2] != 't')))) *ns++ = 'p';
	strcpy(ns, cp);

	return newopts;
}

static void usage(void) {
	fprintf(stderr, "usage:\tps [-ahjlmrTuvwxL] [-O|o fmt] [-p pid] [-t tty]\n");
	exit(1);
}
