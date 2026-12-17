/*
 * Copyright (c) 1989, 1993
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
 *	@(#)pwd.h	8.2 (Berkeley)
 */

#ifndef __PWD_H__
#define __PWD_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/time.h>

#define _PATH_PASSWD "/etc/passwd"

#define _PW_KEYBYNAME '1' /* stored by name */
#define _PW_KEYBYNUM  '2' /* stored by entry in the "file" */
#define _PW_KEYBYUID  '3' /* stored by uid */

#define _PASSWORD_EFMT1 '_' /* extended encryption format */

#define _PASSWORD_LEN 128 /* max length, not counting NULL */

struct passwd {
	char*  pw_name;	  /* user name */
	char*  pw_passwd; /* encrypted password */
	int    pw_uid;	  /* user uid */
	int    pw_gid;	  /* user gid */
	time_t pw_change; /* password change time */
	char*  pw_class;  /* user access class */
	char*  pw_gecos;  /* Honeywell login info */
	char*  pw_dir;	  /* home directory */
	char*  pw_shell;  /* default shell */
	time_t pw_expire; /* account expiration */
};

__BEGIN_EXTERN_C__

struct passwd* getpwuid(uid_t uid);
struct passwd* getpwnam(const char* name);
struct passwd* getpwent(void);
int	       setpassent(int stayopen);
void	       setpwent(void);
void	       endpwent(void);
char*	       user_from_uid(uid_t uid, int nouser);
int	       uid_from_user(const char* name, uid_t* uid);

__END_EXTERN_C__

#endif
