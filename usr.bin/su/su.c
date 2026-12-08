/*
 * Copyright (c) 1988, 1993, 1994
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

#include <sys/param.h>
#include <sys/time.h>
#include <sys/resource.h>

#include <err.h>
#include <errno.h>
#include <grp.h>
#include <paths.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

#define ARGSTR "-flm"

char* ontty(void);
int   chshell(char*);

int main(int argc, char** argv) {
	extern char**  environ;
	struct passwd* pwd;
	char *	       p, **g, *user, *shell, *username, *cleanenv[2], *nargv[4], **np;
	struct group*  gr;
	uid_t	       ruid;
	int	       asme, ch, asthem, fastlogin, prio;
	enum {
		UNSET,
		YES,
		NO
	} iscsh = UNSET;
	char shellbuf[MAXPATHLEN];

	np    = &nargv[3];
	*np-- = NULL;
	asme = asthem = fastlogin = 0;
	while((ch = getopt(argc, argv, ARGSTR)) != EOF)
		switch((char)ch) {
		case 'f':
			fastlogin = 1;
			break;
		case '-':
		case 'l':
			asme   = 0;
			asthem = 1;
			break;
		case 'm':
			asme   = 1;
			asthem = 0;
			break;
		case '?':
		default:
			(void)fprintf(stderr, "usage: su [%s] [login]\n",
				      ARGSTR);
			exit(1);
		}
	argv += optind;

	errno = 0;
	prio  = getpriority(PRIO_PROCESS, 0);
	if(errno)
		prio = 0;
	(void)setpriority(PRIO_PROCESS, 0, -2);
	openlog("su", LOG_CONS, 0);

	/* get current login name and shell */
	ruid	 = getuid();
	username = getlogin();
	if(username == NULL || (pwd = getpwnam(username)) == NULL ||
	   pwd->pw_uid != ruid)
		pwd = getpwuid(ruid);
	if(pwd == NULL)
		errx(1, "who are you?");
	username = strdup(pwd->pw_name);
	if(username == NULL)
		err(1, NULL);
	if(asme)
		if(pwd->pw_shell && *pwd->pw_shell)
			shell = strcpy(shellbuf, pwd->pw_shell);
		else {
			shell = _PATH_BSHELL;
			iscsh = NO;
		}

	/* get target login information, default to root */
	user = *argv ? *argv : "root";
	if((pwd = getpwnam(user)) == NULL) {
		fprintf(stderr, "su: unknown login %s\n", user);
		exit(1);
	}

	if(ruid) {
		{
			/* only allow those in group zero to su to root. */
			if(pwd->pw_uid == 0 && (gr = getgrgid((gid_t)0)))
				for(g = gr->gr_mem;; ++g) {
					if(!*g)
						errx(1,
						     "you are not in the correct group to su %s.",
						     user);
					if(strcmp(username, *g) == 0)
						break;
				}
			/* if target requires a password, verify it */
			if(*pwd->pw_passwd) {
				p = getpass("Password:");
				if(strcmp(pwd->pw_passwd, crypt(p, pwd->pw_passwd))) {
					fprintf(stderr, "Sorry\n");
					syslog(LOG_AUTH | LOG_WARNING,
					       "BAD SU %s to %s%s", username,
					       user, ontty());
					exit(1);
				}
			}
		}
	}

	if(asme) {
		/* if asme and non-standard target shell, must be root */
		if(!chshell(pwd->pw_shell) && ruid)
			errx(1, "permission denied (shell).");
	} else if(pwd->pw_shell && *pwd->pw_shell) {
		shell = pwd->pw_shell;
		iscsh = UNSET;
	} else {
		shell = _PATH_BSHELL;
		iscsh = NO;
	}

	/* if we're forking a csh, we want to slightly muck the args */
	if(iscsh == UNSET) {
		if(p = strrchr(shell, '/'))
			++p;
		else
			p = shell;
		iscsh = strcmp(p, "csh") ? NO : YES;
	}

	/* set permissions */
	if(setgid(pwd->pw_gid) < 0)
		err(1, "setgid");
	if(initgroups(user, pwd->pw_gid))
		errx(1, "initgroups failed");
	if(setuid(pwd->pw_uid) < 0)
		err(1, "setuid");

	if(!asme) {
		if(asthem) {
			p	    = getenv("TERM");
			cleanenv[0] = _PATH_DEFPATH;
			cleanenv[1] = NULL;
			environ	    = cleanenv;
			(void)setenv("TERM", p, 1);
			if(chdir(pwd->pw_dir) < 0)
				errx(1, "no directory");
		}
		if(asthem || pwd->pw_uid)
			(void)setenv("USER", pwd->pw_name, 1);
		(void)setenv("HOME", pwd->pw_dir, 1);
		(void)setenv("SHELL", shell, 1);
	}

	if(iscsh == YES) {
		if(fastlogin)
			*np-- = "-f";
		if(asme)
			*np-- = "-m";
	}

	/* csh strips the first character... */
	*np = asthem ? "-su" : iscsh == YES ? "_su"
					    : "su";

	if(ruid != 0)
		syslog(LOG_NOTICE | LOG_AUTH, "%s to %s%s",
		       username, user, ontty());

	(void)setpriority(PRIO_PROCESS, 0, prio);

	execv(shell, np);
	err(1, "%s", shell);
}

int chshell(char* sh) {
	char* cp;

	while((cp = getusershell()) != NULL)
		if(strcmp(cp, sh) == 0)
			return (1);
	return (0);
}

char* ontty(void) {
	char*	    p;
	static char buf[MAXPATHLEN + 4];

	buf[0] = 0;
	if(p = ttyname(STDERR_FILENO))
		snprintf(buf, sizeof(buf), " on %s", p);
	return (buf);
}
