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
 *	@(#)extern.h	8.1 (Berkeley) 5/31/93
 */

extern VAR     var[];
extern VARENT *vhead, *vtail;
extern int     eval, termwidth, totwidth;
extern time_t  now;

void   command(KINFO* k, VARENT* v);
void   cputime(KINFO* k, VARENT* v);
double getpcpu(KINFO* k);
void   logname(KINFO* k, VARENT* v);
void   longtname(KINFO* k, VARENT* v);
void   lstarted(KINFO* k, VARENT* v);
void   parsefmt(char* fmt);
void   pcpu(KINFO* k, VARENT* v);
void   printheader(void);
void   pvar(KINFO* k, VARENT* v);
void   rssize(KINFO* k, VARENT* v);
void   runame(KINFO* k, VARENT* v);
void   showkey(void);
void   started(KINFO* k, VARENT* v);
void   state(KINFO* k, VARENT* v);
void   tname(KINFO* k, VARENT* v);
void   ucomm(KINFO* k, VARENT* v);
void   uname(KINFO* k, VARENT* v);
void   vsize(KINFO* k, VARENT* v);
