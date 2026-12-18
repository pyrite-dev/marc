/*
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
 */

#include <sys/types.h>

#include <util.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <utmp.h>
#include <stdio.h>

void login(struct utmp* ut) {
	struct utmp cur;
	off_t	    pos;
	off_t	    freepos;
	int	    fd;
	int	    tty;

	tty = ttyslot();
	if((fd = open(_PATH_UTMP, O_RDWR | O_CREAT, 0644)) >= 0) {
		if(tty > 0) {
			pos = (off_t)tty * (off_t)sizeof(struct utmp);
		} else {
			pos	= -1;
			freepos = -1;
			while(read(fd, &cur, sizeof(cur)) ==
			      (int)sizeof(cur)) {
				off_t here;

				here = lseek(fd, 0, L_INCR) -
				       (off_t)sizeof(cur);
				if(strncmp(cur.ut_line, ut->ut_line,
					   UT_LINESIZE) == 0) {
					pos = here;
					break;
				}
				if(freepos < 0 && cur.ut_name[0] == '\0')
					freepos = here;
			}
			if(pos < 0)
				pos = freepos;
		}
		if(pos >= 0)
			(void)lseek(fd, pos, L_SET);
		else
			(void)lseek(fd, 0, L_XTND);
		(void)write(fd, ut, sizeof(struct utmp));
		(void)close(fd);
	}
	if((fd = open(_PATH_WTMP, O_WRONLY | O_APPEND | O_CREAT, 0644)) >= 0) {
		(void)write(fd, ut, sizeof(struct utmp));
		(void)close(fd);
	}
}
