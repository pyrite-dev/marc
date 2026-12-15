/*
 * Copyright (c) 1983, 1989, 1993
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
 *      @(#)nameser.h	8.2 (Berkeley) 2/16/94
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

#ifndef _NAMESER_H_
#define _NAMESER_H_

#include <sys/types.h>
#include <sys/cdefs.h>

#define PACKETSZ  512
#define MAXDNAME  256
#define MAXCDNAME 255
#define MAXLABEL  63
#define QFIXEDSZ  4
#define RRFIXEDSZ 10

#define NAMESERVER_PORT 53

#define QUERY  0x0
#define IQUERY 0x1
#define STATUS 0x2

#define NOERROR	 0
#define FORMERR	 1
#define SERVFAIL 2
#define NXDOMAIN 3
#define NOTIMP	 4
#define REFUSED	 5

#define T_A	   1
#define T_NS	   2
#define T_MD	   3
#define T_MF	   4
#define T_CNAME	   5
#define T_SOA	   6
#define T_MB	   7
#define T_MG	   8
#define T_MR	   9
#define T_NULL	   10
#define T_WKS	   11
#define T_PTR	   12
#define T_HINFO	   13
#define T_MINFO	   14
#define T_MX	   15
#define T_TXT	   16
#define T_RP	   17
#define T_AFSDB	   18
#define T_NSAP	   22
#define T_NSAP_PTR 23
#define T_UINFO	   100
#define T_UID	   101
#define T_GID	   102
#define T_UNSPEC   103
#define T_AXFR	   252
#define T_MAILB	   253
#define T_MAILA	   254
#define T_ANY	   255

#define C_IN	1
#define C_CHAOS 3
#define C_HS	4
#define C_ANY	255

#define LITTLE_ENDIAN 1234
#define BIG_ENDIAN    4321
#ifdef __LITTLE_ENDIAN__
#define BYTE_ORDER LITTLE_ENDIAN
#else
#define BYTE_ORDER BIG_ENDIAN
#endif

typedef struct {
	u_short id;
#if BYTE_ORDER == BIG_ENDIAN
	u_int qr : 1;
	u_int opcode : 4;
	u_int aa : 1;
	u_int tc : 1;
	u_int rd : 1;
	u_int ra : 1;
	u_int pr : 1;
	u_int unused : 2;
	u_int rcode : 4;
#else
	u_int rd : 1;
	u_int tc : 1;
	u_int aa : 1;
	u_int opcode : 4;
	u_int qr : 1;
	u_int rcode : 4;
	u_int unused : 2;
	u_int pr : 1;
	u_int ra : 1;
#endif
	u_short qdcount;
	u_short ancount;
	u_short nscount;
	u_short arcount;
} HEADER;

#define INDIR_MASK 0xc0

struct rrec {
	short	  r_zone;
	short	  r_class;
	short	  r_type;
	u_int32_t r_ttl;
	int	  r_size;
	char*	  r_data;
};

__BEGIN_EXTERN_C__

u_short	  _getshort(u_char* msgp);
u_int32_t _getlong(u_char* msgp);

__END_EXTERN_C__

#define GETSHORT(s, cp) \
	{ \
		u_char* t_cp = (u_char*)(cp); \
		(s)	     = ((u_short)t_cp[0] << 8) | (u_short)t_cp[1]; \
		(cp) += 2; \
	}

#define GETLONG(l, cp) \
	{ \
		u_char* t_cp = (u_char*)(cp); \
		(l)	     = (((u_int32_t)t_cp[0]) << 24) | (((u_int32_t)t_cp[1]) << 16) | (((u_int32_t)t_cp[2]) << 8) | (((u_int32_t)t_cp[3])); \
		(cp) += 4; \
	}

#define PUTSHORT(s, cp) \
	{ \
		u_short t_s  = (u_short)(s); \
		u_char* t_cp = (u_char*)(cp); \
		*t_cp++	     = t_s >> 8; \
		*t_cp	     = t_s; \
		(cp) += 2; \
	}

#define PUTLONG(l, cp) \
	{ \
		u_int32_t t_l  = (u_int32_t)(l); \
		u_char*	  t_cp = (u_char*)(cp); \
		*t_cp++	       = t_l >> 24; \
		*t_cp++	       = t_l >> 16; \
		*t_cp++	       = t_l >> 8; \
		*t_cp	       = t_l; \
		(cp) += 4; \
	}

#endif
