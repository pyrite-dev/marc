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

#include <sys/time.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <netinet/in.h>
#include <arpa/nameser.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <errno.h>
#include <resolv.h>
#include <unistd.h>
#include <string.h>

static int read_exact(int s, char* cp, int len) {
	fd_set	       dsmask;
	struct timeval timeout;
	int	       n;

	while(len > 0) {
		FD_ZERO(&dsmask);
		FD_SET(s, &dsmask);
		timeout.tv_sec	= _res.retrans;
		timeout.tv_usec = 0;
		n		= select(s + 1, &dsmask, NULL, NULL, &timeout);
		if(n < 0 && errno == EINTR) continue;
		if(n <= 0) {
			if(n == 0) errno = ETIMEDOUT;
			return -1;
		}
		n = read(s, cp, len);
		if(n < 0 && errno == EINTR) continue;
		if(n <= 0) return -1;
		cp += n;
		len -= n;
	}
	return 0;
}

static int send_vc(const char* buf, int buflen, char* answer,
		   int anslen, int ns) {
	HEADER*	     anhp = (HEADER*)answer;
	struct iovec iov[2];
	u_short	     len;
	int	     s, resplen, truncated;
	char	     junk[512];

	s = socket(AF_INET, SOCK_STREAM, 0);
	if(s < 0) return -1;
	if(connect(s, (struct sockaddr*)&_res.nsaddr_list[ns],
		   sizeof(struct sockaddr_in)) < 0) {
		close(s);
		return -1;
	}
	len		= htons((u_short)buflen);
	iov[0].iov_base = &len;
	iov[0].iov_len	= sizeof(len);
	iov[1].iov_base = (char*)buf;
	iov[1].iov_len	= buflen;
	if(writev(s, iov, 2) != (ssize_t)(sizeof(len) + buflen)) {
		close(s);
		return -1;
	}
	if(read_exact(s, answer, sizeof(u_short)) < 0) {
		close(s);
		return -1;
	}
	resplen	  = ntohs(*(u_short*)answer);
	truncated = 0;
	if(resplen > anslen) {
		len	  = anslen;
		truncated = 1;
	} else
		len = resplen;
	if(read_exact(s, answer, len) < 0) {
		close(s);
		return -1;
	}
	if(truncated) {
		anhp->tc = 1;
		len	 = resplen - anslen;
		while(len > 0) {
			int n = len > (int)sizeof(junk) ? (int)sizeof(junk) : len;

			if(read_exact(s, junk, n) < 0) break;
			len -= n;
		}
		resplen = anslen;
	}
	close(s);
	return resplen;
}

int res_send(const char* buf, int buflen, char* answer, int anslen) {
	HEADER*		   hp	= (HEADER*)buf;
	HEADER*		   anhp = (HEADER*)answer;
	fd_set		   dsmask;
	struct timeval	   timeout;
	struct sockaddr_in from;
	socklen_t	   fromlen;
	u_short		   id;
	u_int		   badns;
	int		   s, n, try, ns, v_circuit, resplen;
	int		   gotsomewhere = 0;
	int		   terrno	= ETIMEDOUT;

	if(!(_res.options & RES_INIT)) res_init();
	if(_res.nscount == 0) {
		errno = ECONNREFUSED;
		return -1;
	}
	v_circuit = (_res.options & RES_USEVC) || buflen > PACKETSZ;
	id	  = hp->id;
	badns	  = 0;

	for(try = 0; try < _res.retry; try++) {
		for(ns = 0; ns < _res.nscount; ns++) {
			if(badns & (1u << ns)) continue;
			if(v_circuit) {
				resplen = send_vc(buf, buflen, answer,
						  anslen, ns);
				if(resplen < 0) {
					terrno = errno;
					continue;
				}
				if(id != anhp->id) continue;
				return resplen;
			}
			s = socket(AF_INET, SOCK_DGRAM, 0);
			if(s < 0) {
				terrno = errno;
				continue;
			}
			if(connect(s, (struct sockaddr*)&_res.nsaddr_list[ns],
				   sizeof(struct sockaddr_in)) < 0 ||
			   send(s, buf, buflen, 0) != buflen) {
				terrno = errno;
				close(s);
				continue;
			}
			timeout.tv_sec	= _res.retrans;
			timeout.tv_usec = 0;
		wait:
			FD_ZERO(&dsmask);
			FD_SET(s, &dsmask);
			n = select(s + 1, &dsmask, NULL, NULL, &timeout);
			if(n < 0 && errno == EINTR) goto wait;
			if(n <= 0) {
				gotsomewhere = 1;
				close(s);
				continue;
			}
			fromlen = sizeof(from);
			resplen = recvfrom(s, answer, anslen, 0,
					   (struct sockaddr*)&from, &fromlen);
			if(resplen <= 0) {
				terrno = errno;
				close(s);
				continue;
			}
			gotsomewhere = 1;
			if(id != anhp->id) goto wait;
			if(from.sin_addr.s_addr !=
			       _res.nsaddr_list[ns].sin_addr.s_addr ||
			   from.sin_port != _res.nsaddr_list[ns].sin_port)
				goto wait;
			close(s);
			if(anhp->rcode == SERVFAIL ||
			   anhp->rcode == NOTIMP ||
			   anhp->rcode == REFUSED) {
				badns |= (1u << ns);
				continue;
			}
			if(!(_res.options & RES_IGNTC) && anhp->tc) {
				resplen = send_vc(buf, buflen, answer,
						  anslen, ns);
				if(resplen < 0) {
					terrno = errno;
					continue;
				}
				if(id != anhp->id) continue;
			}
			return resplen;
		}
		if(v_circuit) break;
	}
	if(v_circuit)
		errno = terrno;
	else if(gotsomewhere == 0)
		errno = ECONNREFUSED;
	else
		errno = ETIMEDOUT;
	return -1;
}

void _res_close(void) {
	/* no persistent socket */
}
