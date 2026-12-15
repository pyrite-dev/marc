/*-
 * Copyright (c) 1983, 1987, 1989, 1993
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
 *	@(#)resolv.h	8.1 (Berkeley) 6/2/93
 *	$Id: resolv.h,v 4.9.1.2 1993/05/17 09:59:01 vixie Exp $
 * -
 * Portions Copyright (c) 1993 by Digital Equipment Corporation.
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies, and that
 * the name of Digital Equipment Corporation not be used in advertising or
 * publicity pertaining to distribution of the document or software without
 * specific, written prior permission.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND DIGITAL EQUIPMENT CORP. DISCLAIMS ALL
 * WARRANTIES WITH REGARD TO THIS SOFTWARE, INCLUDING ALL IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS.   IN NO EVENT SHALL DIGITAL EQUIPMENT
 * CORPORATION BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL
 * DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR
 * PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS
 * ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
 * SOFTWARE.
 * -
 * --Copyright--
 */

#ifndef _RESOLV_H_
#define _RESOLV_H_

#include <sys/types.h>
#include <sys/cdefs.h>
#include <netinet/in.h>
#include <arpa/nameser.h>

#ifndef _PATH_RESCONF
#define _PATH_RESCONF "/etc/resolv.conf"
#endif

#define MAXNS		 3
#define MAXDFLSRCH	 3
#define MAXDNSRCH	 6
#define LOCALDOMAINPARTS 2

#define RES_TIMEOUT 5

struct __res_state {
	int		   retrans;
	int		   retry;
	long		   options;
	int		   nscount;
	struct sockaddr_in nsaddr_list[MAXNS];
#define nsaddr nsaddr_list[0]
	u_short id;
	char*	dnsrch[MAXDNSRCH + 1];
	char	defdname[MAXDNAME];
};

#define RES_INIT     0x0001
#define RES_DEBUG    0x0002
#define RES_AAONLY   0x0004
#define RES_USEVC    0x0008
#define RES_PRIMARY  0x0010
#define RES_IGNTC    0x0020
#define RES_RECURSE  0x0040
#define RES_DEFNAMES 0x0080
#define RES_STAYOPEN 0x0100
#define RES_DNSRCH   0x0200

#define RES_DEFAULT (RES_RECURSE | RES_DEFNAMES | RES_DNSRCH)

extern struct __res_state _res;

#define dn_skipname __dn_skipname
#define hostalias   __hostalias
#define putlong	    __putlong
#define putshort    __putshort

__BEGIN_EXTERN_C__

int   __dn_skipname(const u_char* comp_dn, const u_char* eom);
char* __hostalias(const char* name);
void  __putlong(u_int32_t l, u_char* msgp);
void  __putshort(u_short s, u_char* msgp);

int dn_comp(const u_char* exp_dn, u_char* comp_dn, int length,
	    u_char** dnptrs, u_char** lastdnptr);
int dn_expand(const u_char* msg, const u_char* eomorig,
	      const u_char* comp_dn, u_char* exp_dn, int length);
int res_init(void);
int res_mkquery(int op, const char* dname, int class, int type,
		const char* data, int datalen, const char* newrr_in,
		char* buf, int buflen);
int res_send(const char* buf, int buflen, char* answer, int anslen);
int res_query(const char* name, int class, int type,
	      u_char* answer, int anslen);
int res_search(const char* name, int class, int type,
	       u_char* answer, int anslen);
int res_querydomain(const char* name, const char* domain, int class,
		    int type, u_char* answer, int anslen);

__END_EXTERN_C__

#endif
