/*-
 * Copyright (c) 1992, 1993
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
 *
 *	@(#)extern.h	8.1 (Berkeley) 5/31/93
 */

#include <sys/cdefs.h>

void a(FILE*, int*);

#ifdef STDIO
long add_line(char*, long);
#endif
#ifdef DBI
recno_t add_line(char*, long);
#endif
#ifdef MEMORY
char* add_line(char*, long);
#endif

int   address_check(LINE*, LINE*);
LINE* address_conv(LINE*, FILE*, int*);
void  bang(FILE*, int*);
void  c(FILE*, int*);
void  cmd_loop(FILE*, int*);
void  d(FILE*, int*);
void  d_do(void);
int   dig_num_conv(FILE*, int*);
void  e(FILE*, int*);
void  e2(FILE*, int*);
void  ed_exit(int);
int   edwrite(FILE*, LINE*, LINE*);
void  equal(FILE*, int*);
void  f(FILE*, int*);
char* filename(FILE*, int*);
void  g(FILE*, int*);
#ifdef STDIO
void get_line(long, int);
#endif
#ifdef DBI
void get_line(recno_t, int);
#endif
#ifdef MEMORY
void get_line(char*, int);
#endif
LINE* get_mark(FILE*, int*);
char* get_pattern(int, FILE*, int*, int);
void  i(FILE*, int*);
long  input_lines(FILE*, int*);
void  j(FILE*, int*);
void  ku_chk(LINE*, LINE*, LINE*);
void  l(FILE*, int*);
int   line_number(LINE*);
void  m(FILE*, int*);
LINE* num_to_address(int, int*);
void  p(FILE*, int*, int);
void  q(FILE*, int*);
void  r(FILE*, int*);
int   rol(FILE*, int*);
void  s(FILE*, int*);
LINE* search(FILE*, int*);
LINE* search_r(FILE*, int*);
void  set_mark(FILE*, int*);
void  t(FILE*, int*);
void  u(FILE*, int*);
void  u_add_stk(LINE**);
void  u_clr_stk(void);
void  u_pop_n_swap(LINE**);
void  undo(void);
void  do_hup(void);
void  w(FILE*, int*);
void  z(FILE*, int*);

#ifdef REG_STARTEND
char* re_replace(char*, size_t, regmatch_t[], char*);
int   regexec_n(regex_t*,
		char*, size_t, regmatch_t[], int, int, size_t, int);
#else
char* re_replace(char*, size_t, regmatch_t[], char*, size_t);
int   regexec_n(regex_t*,
		char*, size_t, regmatch_t[], int, int, size_t*, int);
#endif
