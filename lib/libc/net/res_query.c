/*-
 * Copyright (c) 1988, 1993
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
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <netdb.h>
#include <resolv.h>
#include <stdio.h>
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#if PACKETSZ > 1024
#define MAXPACKET PACKETSZ
#else
#define MAXPACKET 1024
#endif

int res_query(const char* name, int class, int type,
	      u_char* answer, int anslen) {
	char	buf[MAXPACKET];
	HEADER* hp;
	int	n;

	if((_res.options & RES_INIT) == 0) res_init();
	if(_res.nscount == 0) {
		errno	= ECONNREFUSED;
		h_errno = TRY_AGAIN;
		return -1;
	}
	n = res_mkquery(QUERY, name, class, type, NULL, 0, NULL,
			buf, sizeof(buf));
	if(n <= 0) {
		h_errno = NO_RECOVERY;
		return n;
	}
	n = res_send(buf, n, (char*)answer, anslen);
	if(n < 0) {
		h_errno = TRY_AGAIN;
		return n;
	}
	if(n < (int)sizeof(HEADER)) {
		h_errno = NO_RECOVERY;
		return -1;
	}
	hp = (HEADER*)answer;
	if(hp->rcode != NOERROR || ntohs(hp->ancount) == 0) {
		switch(hp->rcode) {
		case NXDOMAIN:
			h_errno = HOST_NOT_FOUND;
			break;
		case SERVFAIL:
			h_errno = TRY_AGAIN;
			break;
		case NOERROR:
			h_errno = NO_DATA;
			break;
		default:
			h_errno = NO_RECOVERY;
			break;
		}
		return -1;
	}
	return n;
}

int res_search(const char* name, int class, int type,
	       u_char* answer, int anslen) {
	const char* cp;
	char**	    domain;
	int	    n, ret, got_nodata = 0;

	if((_res.options & RES_INIT) == 0) res_init();
	if(_res.nscount == 0) {
		errno	= ECONNREFUSED;
		h_errno = HOST_NOT_FOUND;
		return -1;
	}
	errno	= 0;
	h_errno = HOST_NOT_FOUND;
	for(cp = name, n = 0; *cp; cp++)
		if(*cp == '.') n++;
	if(n == 0 && (cp = __hostalias(name)) != NULL)
		return res_query(cp, class, type, answer, anslen);

	if((n == 0 && (_res.options & RES_DEFNAMES)) ||
	   (n != 0 && cp[-1] != '.' && (_res.options & RES_DNSRCH))) {
		for(domain = _res.dnsrch; *domain != NULL; domain++) {
			if((*domain)[0] == '\0') continue;
			ret = res_querydomain(name, *domain, class, type,
					      answer, anslen);
			if(ret > 0) return ret;
			if(errno == ECONNREFUSED) {
				h_errno = TRY_AGAIN;
				return -1;
			}
			if(h_errno == NO_DATA) got_nodata++;
			if((h_errno != HOST_NOT_FOUND && h_errno != NO_DATA) ||
			   (_res.options & RES_DNSRCH) == 0)
				break;
		}
	}
	if(n != 0 || _res.dnsrch[0] == NULL) {
		ret = res_querydomain(name, NULL, class, type,
				      answer, anslen);
		if(ret > 0) return ret;
	}
	if(got_nodata) h_errno = NO_DATA;
	return -1;
}

int res_querydomain(const char* name, const char* domain, int class,
		    int type, u_char* answer, int anslen) {
	char	    nbuf[2 * MAXDNAME + 2];
	const char* longname = nbuf;
	int	    n;

	if(domain == NULL) {
		n = strlen(name) - 1;
		if(n >= 0 && name[n] == '.' && n < (int)sizeof(nbuf) - 1) {
			bcopy(name, nbuf, n);
			nbuf[n] = '\0';
		} else
			longname = name;
	} else
		sprintf(nbuf, "%.*s.%.*s", MAXDNAME, name, MAXDNAME, domain);
	return res_query(longname, class, type, answer, anslen);
}

char* __hostalias(const char* name) {
	char*	    c1;
	char*	    c2;
	FILE*	    fp;
	char*	    file;
	char	    buf[BUFSIZ];
	static char abuf[MAXDNAME];

	file = getenv("HOSTALIASES");
	if(file == NULL || (fp = fopen(file, "r")) == NULL) return NULL;
	buf[sizeof(buf) - 1] = '\0';
	while(fgets(buf, sizeof(buf), fp) != NULL) {
		for(c1 = buf; *c1 && !isspace((unsigned char)*c1); c1++);
		if(!*c1) break;
		*c1 = '\0';
		if(strcasecmp(buf, name) == 0) {
			while(isspace((unsigned char)*++c1));
			if(!*c1) break;
			for(c2 = c1 + 1; *c2 && !isspace((unsigned char)*c2); c2++);
			abuf[sizeof(abuf) - 1] = *c2 = '\0';
			strncpy(abuf, c1, sizeof(abuf) - 1);
			fclose(fp);
			return abuf;
		}
	}
	fclose(fp);
	return NULL;
}
