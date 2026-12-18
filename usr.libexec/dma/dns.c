/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 2008-2014, Simon Schubert <2@0x2c.org>.
 * Copyright (c) 2008 The DragonFly Project.  All rights reserved.
 *
 * This code is derived from software contributed to The DragonFly Project
 * by Simon Schubert <2@0x2c.org>.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 * 3. Neither the name of The DragonFly Project nor the names of its
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific, prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE
 * COPYRIGHT HOLDERS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
 * OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include "dfcompat.h"

#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <errno.h>
#include <netdb.h>
#include <resolv.h>
#include <string.h>
#include <stdlib.h>

#include "dma.h"

static int
sort_pref(const void* a, const void* b) {
	const struct mx_hostentry *ha = a, *hb = b;
	return (ha->pref - hb->pref);
}

static int
add_host(int pref, const char* host, int port, struct mx_hostentry** he,
	 size_t* ps) {
	struct addrinfo	     hints, *res, *res0 = NULL;
	char		     servname[10];
	struct mx_hostentry* p;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family	  = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_protocol = IPPROTO_TCP;

	snprintf(servname, sizeof(servname), "%d", port);
	switch(getaddrinfo(host, servname, &hints, &res0)) {
	case 0:
		break;
	case EAI_AGAIN:
	case EAI_NONAME:
		goto out;
	default:
		return (-1);
	}

	for(res = res0; res != NULL; res = res->ai_next) {
		/* keep one spare entry for the terminator */
		p = reallocf(*he, (*ps + 2) * sizeof(**he));
		if(p == NULL)
			goto out;
		*he = p;
		p   = &(*he)[*ps];
		memset(p, 0, sizeof(*p));
		strlcpy(p->host, host, sizeof(p->host));
		p->pref	      = pref;
		p->ai	      = *res;
		p->ai.ai_addr = NULL;
		p->ai.ai_next = NULL;
		memcpy(&p->sa, res->ai_addr, res->ai_addrlen);
		getnameinfo((struct sockaddr*)&p->sa, p->ai.ai_addrlen,
			    p->addr, sizeof(p->addr), NULL, 0, NI_NUMERICHOST);
		(*ps)++;
	}
	freeaddrinfo(res0);
	return (0);
out:
	if(res0 != NULL)
		freeaddrinfo(res0);
	return (1);
}

static int
get16(const unsigned char* p) {
	return ((p[0] << 8) | p[1]);
}

/* Skip a possibly compressed name; return offset past it or -1. */
static int
skip_name(const unsigned char* msg, int len, int off) {
	while(off < len) {
		int n = msg[off];
		if(n == 0)
			return (off + 1);
		if((n & 0xc0) == 0xc0)
			return (off + 2 <= len ? off + 2 : -1);
		off += n + 1;
	}
	return (-1);
}

int dns_get_mx_list(const char* host, int port, struct mx_hostentry** he,
		    int no_mx) {
	char		     outname[MAXDNAME];
	char		     searchhost[MAXDNAME];
	unsigned char*	     ans;
	struct mx_hostentry* hosts   = NULL;
	size_t		     nhosts  = 0;
	int		     anssz   = 8192;
	int		     have_mx = 0;
	int		     err     = 0;
	int		     recurse = 0;
	int		     i, qd, an, off, rlen;

	*he = NULL;
	if(no_mx)
		goto out;
	ans = malloc(anssz);
	if(ans == NULL)
		return (1);
	res_init();
	strlcpy(searchhost, host, sizeof(searchhost));

repeat:
	rlen = res_search(searchhost, C_IN, T_MX, ans, anssz);
	if(rlen < 0) {
		switch(h_errno) {
		case NO_DATA:
			goto out;
		case TRY_AGAIN:
			err = 1;
			goto out;
		default:
			err = -1;
			goto out;
		}
	}
	if(rlen < 12) {
		err = 1;
		goto out;
	}
	if((ans[3] & 0x0f) == 3) { /* NXDOMAIN */
		err = -1;
		goto out;
	}
	qd  = get16(ans + 4);
	an  = get16(ans + 6);
	off = 12;
	for(i = 0; i < qd; i++) {
		off = skip_name(ans, rlen, off);
		if(off < 0 || off + 4 > rlen) {
			err = 1;
			goto out;
		}
		off += 4;
	}
	for(i = 0; i < an; i++) {
		int type, rdlen, pref;
		off = skip_name(ans, rlen, off);
		if(off < 0 || off + 10 > rlen) {
			err = 1;
			goto out;
		}
		type  = get16(ans + off);
		rdlen = get16(ans + off + 8);
		off += 10;
		if(off + rdlen > rlen) {
			err = 1;
			goto out;
		}
		if(type == T_MX && rdlen >= 3) {
			have_mx = 1;
			pref	= get16(ans + off);
			if(dn_expand(ans, ans + rlen, ans + off + 2,
				     (unsigned char*)outname,
				     sizeof(outname)) < 0) {
				err = 1;
				goto out;
			}
			if(add_host(pref, outname, port, &hosts,
				    &nhosts) == -1) {
				err = -1;
				goto out;
			}
		} else if(type == T_CNAME && !have_mx) {
			if(dn_expand(ans, ans + rlen, ans + off,
				     (unsigned char*)outname,
				     sizeof(outname)) < 0) {
				err = 1;
				goto out;
			}
			if(recurse++ > 10) {
				err = -1;
				goto out;
			}
			strlcpy(searchhost, outname, sizeof(searchhost));
			goto repeat;
		}
		off += rdlen;
	}
out:
	if(!no_mx)
		free(ans);
	if(err == 0) {
		if(!have_mx)
			err = add_host(0, host, port, &hosts, &nhosts);
		else if(nhosts == 0)
			err = 1;
	}
	if(nhosts > 0) {
		qsort(hosts, nhosts, sizeof(*hosts), sort_pref);
		*hosts[nhosts].host = 0;
		*he		    = hosts;
	} else {
		free(hosts);
		*he = NULL;
	}
	return (err);
}
