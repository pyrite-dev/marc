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

#include <err.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ps.h"

static VAR* findvar(char* p);
static int  vcmp(const void* a, const void* b);

/* Compute offset in struct procinfo. */
#define POFF(x) offsetof(struct procinfo, x)

#define UIDFMT	"d"
#define UIDLEN	5
#define PIDFMT	"d"
#define PIDLEN	5
#define USERLEN 8

VAR var[] = {
    {"%cpu", "%CPU", NULL, 0, pcpu, 4},
    {"command", "COMMAND", NULL, LJUST, command, 16},
    {"cputime", "", "time"},
    {"egid", "EGID", NULL, 0, pvar, UIDLEN, POFF(egid), INT, UIDFMT},
    {"euid", "EUID", NULL, 0, pvar, UIDLEN, POFF(euid), INT, UIDFMT},
    {"gid", "", "egid"},
    {"login", "LOGIN", NULL, LJUST, logname, PROCINFO_LOGIN_MAX},
    {"logname", "", "login"},
    {"lstart", "STARTED", NULL, LJUST, lstarted, 24},
    {"ni", "", "nice"},
    {"nice", "NI", NULL, 0, pvar, 3, POFF(nice), INT, "d"},
    {"pgid", "PGID", NULL, 0, pvar, PIDLEN, POFF(pgid), INT, PIDFMT},
    {"pid", "PID", NULL, 0, pvar, PIDLEN, POFF(pid), INT, PIDFMT},
    {"ppid", "PPID", NULL, 0, pvar, PIDLEN, POFF(ppid), INT, PIDFMT},
    {"rgid", "RGID", NULL, 0, pvar, UIDLEN, POFF(rgid), INT, UIDFMT},
    {"rss", "RSS", NULL, 0, rssize, 6},
    {"rsz", "", "rss"},
    {"ruid", "RUID", NULL, 0, pvar, UIDLEN, POFF(ruid), INT, UIDFMT},
    {"ruser", "RUSER", NULL, LJUST, runame, USERLEN},
    {"sess", "SESS", NULL, 0, pvar, PIDLEN, POFF(sid), INT, PIDFMT},
    {"sid", "", "sess"},
    {"start", "STARTED", NULL, LJUST, started, 8},
    {"stat", "", "state"},
    {"state", "STAT", NULL, 0, state, 4},
    {"threads", "THR", NULL, 0, pvar, 3, POFF(nthreads), INT, "d"},
    {"time", "TIME", NULL, 0, cputime, 9},
    {"tt", "TT", NULL, LJUST, tname, 8},
    {"tty", "TTY", NULL, LJUST, longtname, 8},
    {"ucomm", "UCOMM", NULL, LJUST, ucomm, PROCINFO_CMDNAME_MAX - 1},
    {"uid", "", "euid"},
    {"user", "USER", NULL, LJUST, uname, USERLEN},
    {"vsize", "", "vsz"},
    {"vsz", "VSZ", NULL, 0, vsize, 6},
    {""},
};

void showkey(void) {
	VAR*  v;
	int   i;
	char* p;
	char* sep;

	i   = 0;
	sep = "";
	for(v = var; *(p = v->name); ++v) {
		int len = strlen(p);

		if(termwidth && (i += len + 1) > termwidth) {
			i   = len;
			sep = "\n";
		}
		printf("%s%s", sep, p);
		sep = " ";
	}
	printf("\n");
}

void parsefmt(char* p) {
#define FMTSEP " \t,\n"
	while(p && *p) {
		char*	       cp;
		VAR*	       v;
		struct varent* vent;

		while((cp = strsep(&p, FMTSEP)) != NULL && *cp == '\0');
		if(!(v = findvar(cp))) continue;
		if((vent = malloc(sizeof(struct varent))) == NULL) err(1, NULL);
		vent->var  = v;
		vent->next = NULL;
		if(vhead == NULL) {
			vhead = vtail = vent;
		} else {
			vtail->next = vent;
			vtail	    = vent;
		}
	}
	if(!vhead) errx(1, "no valid keywords");
}

static VAR* findvar(char* p) {
	VAR*  v;
	VAR   key;
	char* hp;

	hp = strchr(p, '=');
	if(hp) *hp++ = '\0';

	key.name = p;
	v	 = bsearch(&key, var, sizeof(var) / sizeof(VAR) - 1, sizeof(VAR), vcmp);

	if(v && v->alias) {
		if(hp) {
			warnx("%s: illegal keyword specification", p);
			eval = 1;
		}
		parsefmt(v->alias);
		return NULL;
	}
	if(!v) {
		warnx("%s: keyword not found", p);
		eval = 1;
	}
	if(hp && v) v->header = hp;
	return v;
}

static int vcmp(const void* a, const void* b) {
	return strcmp(((VAR*)a)->name, ((VAR*)b)->name);
}
