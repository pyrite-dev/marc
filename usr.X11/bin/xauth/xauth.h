/*
 * $XConsortium: xauth.h,v 1.12 91/01/09 17:16:37 rws Exp $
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

#ifndef _XAUTH_H_
#define _XAUTH_H_

#include <stdio.h>
#include <stdlib.h>
#include <X11/Xos.h>
#include <X11/Xauth.h>
#include <X11/Xfuncs.h>

#ifndef True
typedef int Bool;
#define False 0
#define True  1
#endif

extern char* ProgramName;
extern int   verbose;
extern Bool  ignore_locks;
extern Bool  break_locks;
extern Bool  nameserver_timedout;

char* copystring(char* src, int len);
char* get_local_hostname(char* buf, int maxlen);
Bool  parse_displayname(char* displayname, int* familyp, char** hostp,
			int* dpynump, int* scrnump, char** restp);
char* get_hostname(Xauth* auth);
char* get_address_info(int family, char* fulldpyname, int prefix,
		       char* host, int* lenp);
int   process_command(char* inputfilename, int lineno, int argc, char** argv);
int   auth_initialize(char* authfilename);
int   auth_finalize(void);
int   print_help(FILE* fp, char* cmd, char* prefix);
int   dump_numeric(FILE* fp, Xauth* auth);

#endif /* _XAUTH_H_ */
