/*-
 * Copyright (c) 1985, 1989, 1993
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

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <resolv.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

struct __res_state _res = {
    RES_TIMEOUT,
    2,
    RES_DEFAULT,
    0,
};

static char* skipspace(char* cp) {
	while(*cp == ' ' || *cp == '\t') cp++;
	return cp;
}

static void parse_options(char* cp) {
	char* tok;

	while((tok = strtok(cp, " \t\n")) != NULL) {
		cp = NULL;
		if(strncmp(tok, "timeout:", 8) == 0)
			_res.retrans = atoi(tok + 8);
		else if(strncmp(tok, "attempts:", 9) == 0)
			_res.retry = atoi(tok + 9);
		else if(strcmp(tok, "use-vc") == 0)
			_res.options |= RES_USEVC;
		else if(strcmp(tok, "igntc") == 0)
			_res.options |= RES_IGNTC;
		else if(strcmp(tok, "debug") == 0)
			_res.options |= RES_DEBUG;
	}
	if(_res.retrans < 1) _res.retrans = 1;
	if(_res.retrans > 30) _res.retrans = 30;
	if(_res.retry < 1) _res.retry = 1;
	if(_res.retry > 5) _res.retry = 5;
}

int res_init(void) {
	FILE*  fp;
	char*  cp;
	char** pp;
	int    n;
	char   buf[BUFSIZ];
	int    nserv	  = 0;
	int    haveenv	  = 0;
	int    havesearch = 0;

	_res.retrans	 = RES_TIMEOUT;
	_res.retry	 = 2;
	_res.options	 = RES_DEFAULT;
	_res.nscount	 = 0;
	_res.defdname[0] = '\0';
	_res.dnsrch[0]	 = NULL;

	if((cp = getenv("LOCALDOMAIN")) != NULL) {
		strncpy(_res.defdname, cp, sizeof(_res.defdname) - 1);
		_res.defdname[sizeof(_res.defdname) - 1] = '\0';
		if((cp = strpbrk(_res.defdname, " \t\n")) != NULL)
			*cp = '\0';
		haveenv++;
	}

	if((fp = fopen(_PATH_RESCONF, "r")) != NULL) {
		while(fgets(buf, sizeof(buf), fp) != NULL) {
			cp = skipspace(buf);
			if(*cp == ';' || *cp == '#' || *cp == '\n' ||
			   *cp == '\0')
				continue;
			if(strncmp(cp, "domain", 6) == 0 &&
			   isspace((unsigned char)cp[6])) {
				if(haveenv) continue;
				cp = skipspace(cp + 6);
				if(*cp == '\0' || *cp == '\n') continue;
				strncpy(_res.defdname, cp,
					sizeof(_res.defdname) - 1);
				_res.defdname[sizeof(_res.defdname) - 1] = '\0';
				if((cp = strpbrk(_res.defdname, " \t\n")) != NULL)
					*cp = '\0';
				havesearch = 0;
				continue;
			}
			if(strncmp(cp, "search", 6) == 0 &&
			   isspace((unsigned char)cp[6])) {
				if(haveenv) continue;
				cp = skipspace(cp + 6);
				if(*cp == '\0' || *cp == '\n') continue;
				strncpy(_res.defdname, cp,
					sizeof(_res.defdname) - 1);
				_res.defdname[sizeof(_res.defdname) - 1] = '\0';
				if((cp = strchr(_res.defdname, '\n')) != NULL)
					*cp = '\0';
				cp    = _res.defdname;
				pp    = _res.dnsrch;
				*pp++ = cp;
				for(n = 0; *cp && pp < _res.dnsrch + MAXDNSRCH; cp++) {
					if(*cp == ' ' || *cp == '\t') {
						*cp = 0;
						n   = 1;
					} else if(n) {
						*pp++ = cp;
						n     = 0;
					}
				}
				while(*cp != '\0' && *cp != ' ' && *cp != '\t')
					cp++;
				*cp	   = '\0';
				*pp	   = NULL;
				havesearch = 1;
				continue;
			}
			if(strncmp(cp, "nameserver", 10) == 0 &&
			   isspace((unsigned char)cp[10]) && nserv < MAXNS) {
				struct in_addr a;
				char*	       end;

				cp  = skipspace(cp + 10);
				end = strpbrk(cp, " \t\n#;");
				if(end != NULL) *end = '\0';
				if(*cp != '\0' && inet_aton(cp, &a)) {
					_res.nsaddr_list[nserv].sin_len =
					    sizeof(struct sockaddr_in);
					_res.nsaddr_list[nserv].sin_family =
					    AF_INET;
					_res.nsaddr_list[nserv].sin_port =
					    htons(NAMESERVER_PORT);
					_res.nsaddr_list[nserv].sin_addr = a;
					memset(_res.nsaddr_list[nserv].sin_zero,
					       0, sizeof(_res.nsaddr_list[nserv].sin_zero));
					nserv++;
				}
				continue;
			}
			if(strncmp(cp, "options", 7) == 0 &&
			   isspace((unsigned char)cp[7])) {
				parse_options(skipspace(cp + 7));
				continue;
			}
		}
		_res.nscount = nserv;
		fclose(fp);
	}
	if(_res.defdname[0] == 0) {
		if(gethostname(buf, sizeof(_res.defdname)) == 0 &&
		   (cp = strchr(buf, '.')) != NULL)
			strcpy(_res.defdname, cp + 1);
	}

	if(havesearch == 0) {
		pp = _res.dnsrch;
		if(_res.defdname[0] != '\0') {
			*pp++ = _res.defdname;
			for(cp = _res.defdname, n = 0; *cp; cp++)
				if(*cp == '.') n++;
			cp = _res.defdname;
			for(; n >= LOCALDOMAINPARTS &&
			      pp < _res.dnsrch + MAXDFLSRCH;
			    n--) {
				cp    = strchr(cp, '.');
				*pp++ = ++cp;
			}
		}
		*pp = NULL;
	}
	if(_res.id == 0)
		_res.id = (u_short)(getpid() ^ (time(NULL) & 0xffff));
	_res.options |= RES_INIT;
	return 0;
}
