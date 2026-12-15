/*-
 * Copyright (c) 1985, 1993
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

#include <netinet/in.h>
#include <arpa/nameser.h>
#include <resolv.h>
#include <stdio.h>
#include <string.h>

int res_mkquery(int op, const char* dname, int class, int type,
		const char* data, int datalen, const char* newrr_in,
		char* buf, int buflen) {
	HEADER* hp;
	char*	cp;
	int	n;
	char*	dnptrs[10];
	char**	dpp;
	char**	lastdnptr;

	(void)newrr_in;
	if(buf == NULL || buflen < (int)sizeof(HEADER)) return -1;
	bzero(buf, sizeof(HEADER));
	hp = (HEADER*)buf;
	_res.id++;
	hp->id	   = htons(_res.id);
	hp->opcode = op;
	hp->pr	   = (_res.options & RES_PRIMARY) != 0;
	hp->rd	   = (_res.options & RES_RECURSE) != 0;
	hp->rcode  = NOERROR;
	cp	   = buf + sizeof(HEADER);
	buflen -= sizeof(HEADER);
	dpp	  = dnptrs;
	*dpp++	  = buf;
	*dpp++	  = NULL;
	lastdnptr = dnptrs + sizeof(dnptrs) / sizeof(dnptrs[0]);

	switch(op) {
	case QUERY:
		if((buflen -= QFIXEDSZ) < 0) return -1;
		if((n = dn_comp((const u_char*)dname, (u_char*)cp, buflen,
				(u_char**)dnptrs, (u_char**)lastdnptr)) < 0)
			return -1;
		cp += n;
		buflen -= n;
		__putshort(type, (u_char*)cp);
		cp += sizeof(u_int16_t);
		__putshort(class, (u_char*)cp);
		cp += sizeof(u_int16_t);
		hp->qdcount = htons(1);
		if(data == NULL) break;
		buflen -= RRFIXEDSZ;
		if(buflen < 0) return -1;
		if((n = dn_comp((const u_char*)data, (u_char*)cp, buflen,
				(u_char**)dnptrs, (u_char**)lastdnptr)) < 0)
			return -1;
		cp += n;
		buflen -= n;
		if(buflen < RRFIXEDSZ) return -1;
		__putshort(T_NULL, (u_char*)cp);
		cp += sizeof(u_int16_t);
		__putshort(class, (u_char*)cp);
		cp += sizeof(u_int16_t);
		__putlong(0, (u_char*)cp);
		cp += sizeof(u_int32_t);
		__putshort(0, (u_char*)cp);
		cp += sizeof(u_int16_t);
		hp->arcount = htons(1);
		break;
	case IQUERY:
		if(buflen < 1 + RRFIXEDSZ + datalen) return -1;
		*cp++ = '\0';
		__putshort(type, (u_char*)cp);
		cp += sizeof(u_int16_t);
		__putshort(class, (u_char*)cp);
		cp += sizeof(u_int16_t);
		__putlong(0, (u_char*)cp);
		cp += sizeof(u_int32_t);
		__putshort(datalen, (u_char*)cp);
		cp += sizeof(u_int16_t);
		if(datalen) {
			bcopy(data, cp, datalen);
			cp += datalen;
		}
		hp->ancount = htons(1);
		break;
	default:
		return -1;
	}
	return cp - buf;
}
