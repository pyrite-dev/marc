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

#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ps.h"

void printheader(void) {
	VAR*	       v;
	struct varent* vent;

	for(vent = vhead; vent; vent = vent->next) {
		v = vent->var;
		if(v->flag & LJUST) {
			if(vent->next == NULL) {
				printf("%s", v->header);
			} else {
				printf("%-*s", v->width, v->header);
			}
		} else {
			printf("%*s", v->width, v->header);
		}
		if(vent->next != NULL) putchar(' ');
	}
	putchar('\n');
}

void command(KINFO* k, VARENT* ve) {
	VAR*	    v;
	int	    left;
	const char* cp;

	v  = ve->var;
	cp = k->cmdname[0] != '\0' ? k->cmdname : "-";
	if(ve->next == NULL) {
		if(termwidth == UNLIMITED) {
			printf("%s", cp);
		} else {
			left = termwidth - (totwidth - v->width);
			if(left < 1) left = v->width;
			printf("%-.*s", left, cp);
		}
	} else {
		printf("%-*.*s", v->width, v->width, cp);
	}
}

void ucomm(KINFO* k, VARENT* ve) {
	printf("%-*s", ve->var->width, k->cmdname);
}

void logname(KINFO* k, VARENT* ve) {
	printf("%-*s", ve->var->width, k->login);
}

void state(KINFO* k, VARENT* ve) {
	char  buf[16];
	char* cp;

	cp = buf;
	switch(k->state) {
	case PROCINFO_RUN:
		*cp++ = 'R';
		break;
	case PROCINFO_SLEEP:
		*cp++ = 'S';
		break;
	case PROCINFO_STOP:
		*cp++ = 'T';
		break;
	case PROCINFO_ZOMBIE:
		*cp++ = 'Z';
		break;
	default:
		*cp++ = '?';
		break;
	}
	if(k->nice < 0) *cp++ = '<';
	if(k->nice > 0) *cp++ = 'N';
	if(k->sid == k->pid) *cp++ = 's';
	*cp = '\0';
	printf("%-*s", ve->var->width, buf);
}

void uname(KINFO* k, VARENT* ve) {
	printf("%-*.*s", ve->var->width, ve->var->width, user_from_uid(k->euid, 0));
}

void runame(KINFO* k, VARENT* ve) {
	printf("%-*.*s", ve->var->width, ve->var->width, user_from_uid(k->ruid, 0));
}

void tname(KINFO* k, VARENT* ve) {
	printf("%-*s", ve->var->width, k->tty_name[0] != '\0' ? k->tty_name : "-");
}

void longtname(KINFO* k, VARENT* ve) {
	tname(k, ve);
}

void vsize(KINFO* k, VARENT* ve) {
	printf("%*lu", ve->var->width, k->vsz / 1024);
}

void rssize(KINFO* k, VARENT* ve) {
	printf("%*lu", ve->var->width, k->rss / 1024);
}

void cputime(KINFO* k, VARENT* ve) {
	unsigned long secs;
	unsigned long frac;

	if(k->hz > 0) {
		secs = k->cpu_ticks / (unsigned long)k->hz;
		frac = (k->cpu_ticks % (unsigned long)k->hz) * 100 / (unsigned long)k->hz;
	} else {
		secs = 0;
		frac = 0;
	}
	printf("%*lu:%02lu.%02lu", ve->var->width - 6, secs / 60, secs % 60, frac);
}

double getpcpu(KINFO* k) {
	long elapsed;

	if(k->hz <= 0 || k->start_time <= 0) return 0;
	elapsed = (long)(now - k->start_time);
	if(elapsed <= 0) elapsed = 1;
	return 100.0 * ((double)k->cpu_ticks / (double)k->hz) / (double)elapsed;
}

void pcpu(KINFO* k, VARENT* ve) {
	printf("%*.1f", ve->var->width, getpcpu(k));
}

void started(KINFO* k, VARENT* ve) {
	char	  buf[64];
	struct tm tm;
	struct tm nowtm;

	if(k->start_time <= 0) {
		printf("%-*s", ve->var->width, "-");
		return;
	}
	localtime_r(&k->start_time, &tm);
	localtime_r(&now, &nowtm);
	if(tm.tm_year == nowtm.tm_year && tm.tm_yday == nowtm.tm_yday) {
		strftime(buf, sizeof(buf), "%H:%M", &tm);
	} else {
		strftime(buf, sizeof(buf), "%b %d", &tm);
	}
	printf("%-*s", ve->var->width, buf);
}

void lstarted(KINFO* k, VARENT* ve) {
	char	   buf[64];
	struct tm* tm;

	if(k->start_time <= 0) {
		printf("%-*s", ve->var->width, "-");
		return;
	}
	tm = localtime(&k->start_time);
	strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Y", tm);
	printf("%-*s", ve->var->width, buf);
}

void pvar(KINFO* k, VARENT* ve) {
	VAR*  v;
	char  fmt[16];
	char  buf[32];
	char* p;

	v = ve->var;
	p = (char*)k + v->off;
	switch(v->type) {
	case INT:
		snprintf(fmt, sizeof(fmt), "%%%s", v->fmt);
		snprintf(buf, sizeof(buf), fmt, *(int*)p);
		break;
	case UINT:
		snprintf(fmt, sizeof(fmt), "%%%s", v->fmt);
		snprintf(buf, sizeof(buf), fmt, *(unsigned int*)p);
		break;
	case LONG:
		snprintf(fmt, sizeof(fmt), "%%%sl", v->fmt);
		snprintf(buf, sizeof(buf), fmt, *(long*)p);
		break;
	case ULONG:
		snprintf(fmt, sizeof(fmt), "%%%sl", v->fmt);
		snprintf(buf, sizeof(buf), fmt, *(unsigned long*)p);
		break;
	}
	printf("%*s", v->width, buf);
}
