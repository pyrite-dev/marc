/*-
 * Copyright (c) 1994 The Regents of the University of California.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *	This product includes software developed by the University of
 *	California, Berkeley and its contributors.
 * 4. Neither the name of the University nor the names of its contributors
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
 *	@(#)extern.h	8.3 (Berkeley) 10/9/94
 */

struct timeval;
struct fd_set;

void    abort_remote();
void    abortpt();
void    abortrecv();
void    abortsend();
void	account();
int	another();
void	blkfree();
void	cd();
void	cdup();
void	changetype();
void	cmdabort();
void	cmdscanner();
int	command(const char *, ...);
int	confirm();
FILE   *dataconn();
void	delete();
void	disconnect();
void	do_chmod();
void	do_umask();
void	domacro();
char   *domap();
void	doproxy();
char   *dotrans();
int     empty();
void	fatal();
void	get();
struct cmd *getcmd();
int	getit();
int	getreply();
int	globulize();
char   *gunique();
void	help();
char   *hookup();
void	idle();
int     initconn();
void	intr();
void	lcd();
int	login();
void	lostpeer();
void	ls();
void	mabort();
void	macdef();
void	makeargv();
void	makedir();
void	mdelete();
void	mget();
void	mls();
void	modtime();
void	mput();
char   *onoff();
void	newer();
void	proxabort();
void    proxtrans();
void    psabort();
void    pswitch();
void    ptransfer();
void	put();
void	pwd();
void	quit();
void	quote();
void	quote1();
void    recvrequest();
void	reget();
char   *remglob();
void	removedir();
void	renamefile();
void    reset();
void	restart();
void	rmthelp();
void	rmtstatus();
int	ruserpass();
void    sendrequest();
void	setascii();
void	setbell();
void	setbinary();
void	setcase();
void	setcr();
void	setdebug();
void	setform();
void	setftmode();
void	setglob();
void	sethash();
void	setnmap();
void	setntrans();
void	setpassive();
void	setpeer();
void	setport();
void	setprompt();
void	setrunique();
void	setstruct();
void	setsunique();
void	settenex();
void	settrace();
void	settype();
void	setverbose();
void	shell();
void	site();
void	sizecmd();
char   *slurpstring();
void	status();
void	syst();
void    tvsub();
void	user();

extern jmp_buf	abortprox;
extern int	abrtflag;
extern struct	cmd cmdtab[];
extern FILE	*cout;
extern int	data;
extern char    *home;
extern jmp_buf	jabort;
extern int	proxy;
extern char	reply_string[];
extern off_t	restart_point;
extern int	NCMDS;
