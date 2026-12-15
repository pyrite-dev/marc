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

#include <arpa/nameser.h>
#include <netinet/in.h>
#include <resolv.h>
#include <stdio.h>

static int dn_find(const u_char* exp_dn, const u_char* msg,
		   u_char** dnptrs, u_char** lastdnptr);

int dn_expand(const u_char* msg, const u_char* eomorig,
	      const u_char* comp_dn, u_char* exp_dn, int length) {
	u_char* cp;
	u_char* dn;
	u_char* eom;
	int	n	= 1, c;
	int	len	= -1;
	int	checked = 0;

	dn  = exp_dn;
	cp  = (u_char*)comp_dn;
	eom = exp_dn + length;
	while(cp < eomorig && (n = *cp++) != 0) {
		switch(n & INDIR_MASK) {
		case 0:
			if(dn != exp_dn) {
				if(dn >= eom) return -1;
				*dn++ = '.';
			}
			if(dn + n >= eom) return -1;
			checked += n + 1;
			while(--n >= 0) {
				if(cp >= eomorig) return -1;
				if((c = *cp++) == '.') {
					if(dn + n + 2 >= eom) return -1;
					*dn++ = '\\';
				}
				*dn++ = c;
			}
			break;
		case INDIR_MASK:
			if(cp >= eomorig) return -1;
			if(len < 0) len = cp - comp_dn + 1;
			cp = (u_char*)msg + (((n & 0x3f) << 8) | (*cp & 0xff));
			if(cp < msg || cp >= eomorig) return -1;
			checked += 2;
			if(checked >= eomorig - msg) return -1;
			break;
		default:
			return -1;
		}
	}
	if(cp > eomorig || n != 0) return -1;
	*dn = '\0';
	if(len < 0) len = cp - comp_dn;
	return len;
}

int dn_comp(const u_char* exp_dn, u_char* comp_dn, int length,
	    u_char** dnptrs, u_char** lastdnptr) {
	u_char*	 cp;
	u_char*	 dn;
	u_char** cpp = NULL;
	u_char** lpp = NULL;
	u_char*	 sp;
	u_char*	 eob;
	u_char*	 msg = NULL;
	int	 c, l;

	dn  = (u_char*)exp_dn;
	cp  = comp_dn;
	eob = cp + length;
	if(dnptrs != NULL && (msg = *dnptrs++) != NULL) {
		for(cpp = dnptrs; *cpp != NULL; cpp++);
		lpp = cpp;
	}
	for(c = *dn++; c != '\0';) {
		if(msg != NULL) {
			if((l = dn_find(dn - 1, msg, dnptrs, lpp)) >= 0) {
				if(cp + 1 >= eob) return -1;
				*cp++ = (l >> 8) | INDIR_MASK;
				*cp++ = l % 256;
				return cp - comp_dn;
			}
			if(lastdnptr != NULL && cpp < lastdnptr - 1) {
				*cpp++ = cp;
				*cpp   = NULL;
			}
		}
		sp = cp++;
		do {
			if(c == '.') {
				c = *dn++;
				break;
			}
			if(c == '\\') {
				if((c = *dn++) == '\0') break;
			}
			if(cp >= eob) {
				if(msg != NULL) *lpp = NULL;
				return -1;
			}
			*cp++ = c;
		} while((c = *dn++) != '\0');
		if((l = cp - sp - 1) == 0 && c == '\0') {
			cp--;
			break;
		}
		if(l <= 0 || l > MAXLABEL) {
			if(msg != NULL) *lpp = NULL;
			return -1;
		}
		*sp = l;
	}
	if(cp >= eob) {
		if(msg != NULL) *lpp = NULL;
		return -1;
	}
	*cp++ = '\0';
	return cp - comp_dn;
}

int __dn_skipname(const u_char* comp_dn, const u_char* eom) {
	u_char* cp;
	int	n;

	cp = (u_char*)comp_dn;
	while(cp < eom && (n = *cp++) != 0) {
		switch(n & INDIR_MASK) {
		case 0:
			cp += n;
			continue;
		default:
			return -1;
		case INDIR_MASK:
			cp++;
		}
		break;
	}
	if(cp > eom) return -1;
	return cp - comp_dn;
}

static int dn_find(const u_char* exp_dn, const u_char* msg,
		   u_char** dnptrs, u_char** lastdnptr) {
	const u_char* dn;
	u_char*	      cp;
	u_char**      cpp;
	u_char*	      sp;
	int	      n;

	for(cpp = dnptrs; cpp < lastdnptr; cpp++) {
		dn = exp_dn;
		sp = cp = *cpp;
		while((n = *cp++) != 0) {
			switch(n & INDIR_MASK) {
			case 0:
				while(--n >= 0) {
					if(*dn == '.') goto next;
					if(*dn == '\\') dn++;
					if(*dn++ != *cp++) goto next;
				}
				if((n = *dn++) == '\0' && *cp == '\0')
					return sp - msg;
				if(n == '.') continue;
				goto next;
			default:
				return -1;
			case INDIR_MASK:
				cp = (u_char*)msg + (((n & 0x3f) << 8) | *cp);
			}
		}
		if(*dn == '\0') return sp - msg;
	next:;
	}
	return -1;
}

u_short _getshort(u_char* msgp) {
	u_int16_t u;

	GETSHORT(u, msgp);
	return u;
}

u_int32_t _getlong(u_char* msgp) {
	u_int32_t u;

	GETLONG(u, msgp);
	return u;
}

void __putshort(u_short s, u_char* msgp) {
	PUTSHORT(s, msgp);
}

void __putlong(u_int32_t l, u_char* msgp) {
	PUTLONG(l, msgp);
}
