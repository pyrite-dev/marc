/*
 * sh/exec3.c
 * Bourne shell.
 * Builtin commands.
 */

#include "sh.h"
#include <sys/times.h>
#include <sys/param.h> /* HZ defined here */

#define HOUR   (60L * 60L * HZ)
#define MINUTE (60L * HZ)
#define SECOND HZ

char* cd(char*);

#define s_continue s_break
#define s_newgrp   s_login
#define s_readonly s_export
#define SNULL	   ((int (*)(void))0)

typedef struct {
	int   i_hash;
	char* i_name;
	int (*i_func)(void);
} INLINE;

INLINE inls[] = {
    0, ":", s_colon,
    0, ".", s_dot,
    0, "break", s_break,
    0, "continue", s_continue,
    0, "cd", s_cd,
    0, "dirs", s_dirs,
    0, "eval", s_eval,
    0, "exec", s_exec,
    0, "exit", s_exit,
    0, "export", s_export,
    0, "login", s_login,
    0, "newgrp", s_newgrp,
    0, "popd", s_popd,
    0, "pushd", s_pushd,
    0, "read", s_read,
    0, "readonly", s_readonly,
    0, "set", s_set,
    0, "shift", s_shift,
    0, "times", s_times,
    0, "trap", s_trap,
    0, "umask", s_umask,
    0, "unset", s_unset,
    0, "wait", s_wait,
    0, NULL, SNULL};

int shinline(void) {
	int (*s_func)(void);
	INLINE* ip;
	int	ahash;
	int	pid, status;

	if(inls[0].i_hash == 0)
		for(ip = inls; ip->i_name != NULL; ip++)
			ip->i_hash = ihash(ip->i_name);
	if(nargv[0] == NULL)
		return 0;
	ahash = ihash(nargv[0]);
	for(ip = inls; ip->i_name != NULL; ip++)
		if(ip->i_hash == ahash && strcmp(nargv[0], ip->i_name) == 0)
			break;
	if((s_func = ip->i_func) == SNULL)
		return 0;
	if(*niovp != NULL && s_func != s_exec) {
		/* Redirection with built-in command. */
		/* Allowed only with eval, export, readonly, set, times. */
		if(s_func != s_eval && s_func != s_export && s_func != s_set && s_func != s_times) {
			eredir();
			slret = 1;
			return 1;
		}
		if((pid = clone()) == 0) {
			/* Perform redirection in child process. */
			if(redirect(niovp) < 0)
				slret = 1;
			else if(s_func == s_eval)
				slret = (*s_func)();
			else {
				/* Kludge stderr output to stdout. */
				dup2(1, 2);
				close(1);
				slret = (*s_func)();
			}
			exit(slret);
			/* NOTREACHED */
		} else {
			/* Parent waits for child and takes its exit status. */
			while(wait(&status) != pid);
			slret = status >> 8;
		}
	} else
		slret = (*s_func)();
	return 1;
}

int ihash(char* cp) {
	int i;
	for(i = 0; *cp; i += *cp++);
	return i;
}

/*
 * Actual builtin functions.
 */
int s_colon(void) {
	return 0;
}

int s_dot(void) {
	if(nargc == 2) {
		ffind(NULL, NULL, 0);
		if(ffind(vpath, nargv[1], 4))
			return session(SFILE, duplstr(strt, 0));
		else {
			ecantfind(nargv[1]);
			return 1;
		}
	} else if(nargc == 1)
		return 0;
	syntax();
	return 1;
}

int s_break(void) {
	CON* cp;
	int  t;
	int  n;
	int  ret;

	ret = nargv[0][0] == 'b' ? 2 : 1;
	n   = nargc > 1 ? atoi(nargv[1]) : 1;
	for(cp = sesp->s_con; cp; cp = cp->c_next) {
		t = cp->c_node->n_type;
		if((t == NWHILE || t == NFOR || t == NUNTIL) && --n == 0) {
			sesp->s_con = cp;
			longjmp(cp->c_envl, ret);
			break;
		}
		freebuf(cp->c_bpp);
	}
	printe("%s out of bounds", ret == 1 ? "Continue" : "Break");
}

/* s_continue is overlaid with s_break */

int s_cd(void) {
	char* dir;

	if((dir = cd((nargc < 2) ? vhome : nargv[1])) == NULL)
		return -1; /* cd failed */
	if(dstack[dstkp] != NULL)
		sfree(dstack[dstkp]);
	dstack[dstkp] = duplstr(dir, 1); /* update dir stack */
	return 0;
}

int s_dirs(void) {
	int i;

	for(i = dstkp; i >= 0; i--)
		fprintf(stderr, "%s ", dstack[i]);
	fputc('\n', stderr);
}

int s_eval(void) {
	if(nargc > 1)
		return session(SARGV, ++nargv);
	else
		return 0;
}

int s_exec(void) {
	if(redirect(niovp) < 0) {
		if(nargc > 1) {
			exit(1);
			NOTREACHED;
		}
		return 1;
	}
	if(nargc == 1)
		return 0;
	if(no1flag)
		cleanup(2, NULL);
	dflttrp(ICMD);
	++nargv;
	--nargc;
	nenvp = envlvar(nenvp);
	flexec();
	exit(1);
	NOTREACHED;
}

int s_exit(void) {
	if(nargc > 1)
		slret = atoi(nargv[1]);
	reset(RUEXITS);
	NOTREACHED;
}

int s_export(void) {
	int    flag;
	char** varv;

	flag = nargv[0][0] == 'e' ? VEXP : VRDO;
	if(nargc < 2)
		tellvar(flag);
	else
		for(varv = ++nargv; *varv;)
			if(namevar(*varv))
				flagvar(*varv++, flag);
			else
				eillvar(*varv++);
	return 0;
}

int s_login(void) {
	char* cmd;

	cmd = nargv[0][0] == 'l' ? "/usr/bin/login" : "/bin/newgrp";
	execve(cmd, nargv, envlvar(nenvp));
	ecantfind(cmd);
	return 1;
}

/* s_newgrp is overlaid with s_login */

int s_popd(void) {
	int i, j, n, ret;

	if(nargc == 1)
		return popd();
	/*
	 * Kludge to pop one or more specific dir stack elements.
	 * Do args backwards so e.g. "popd 2 3 4" works as expected.
	 * Internal indices [0, dstkp] are user indices [dstkp, 0].
	 */
	for(ret = 0, i = nargc - 1; i > 0; i--) {
		if((n = atoi(nargv[i])) == 0)
			ret |= popd();
		else if(n < 0 || n > dstkp) {
			printe("Illegal arg: %d", n);
			ret = -1;
			continue;
		} else {
			j = dstkp - n;
			if(dstack[j] != NULL)
				sfree(dstack[j]);
			for(; j < dstkp; j++)
				dstack[j] = dstack[j + 1];
			--dstkp;
		}
	}
	return ret;
}

int s_pushd(void) {
	char* dir;
	int   i, ret;

	if(nargc == 1) {
		/* Exchange top two stack elements. */
		if(dstkp == 0)
			return 1; /* only one element on stack */
		dir		  = dstack[dstkp - 1];
		dstack[dstkp - 1] = dstack[dstkp];
		dstack[dstkp]	  = dir;	     /* exchange top two */
		return ((cd(dir) == NULL) ? -1 : 0); /* and cd accordingly */
	}
	/* Push one or more directories to stack. */
	for(ret = 0, i = 1; i < nargc; i++)
		ret |= pushd(nargv[i]);
	return ret;
}

int s_read(void) {
	SES    s;
	int    n, c;
	char** vp;
	int    eol;

	s.s_type = SSTR;
	s.s_flag = 0;
	s.s_ifp	 = stdin;
	s.s_next = sesp;
	sesp	 = &s;
	for(eol = 0, vp = ++nargv, n = --nargc; n; n -= 1, vp += 1) {
		if(n == 1 && !eol) {
			strp = strt;
			c    = collect('\n', 2);
			if(c == '\n')
				--strp;
			*strp = '\0';
		} else if(!eol) {
			readflag = 1;
			c	 = yylex();
			readflag = 0;
		} else
			*strt = '\0';
		if(namevar(*vp))
			assnvar(*vp, duplstr(strt, 0));
		else
			eillvar(*vp);
		eol = c == '\n' || c == EOF;
	}
	sesp = s.s_next;
	return c == EOF;
}

/* s_readonly overlaid with s_export */

int s_set(void) {
	if(nargc < 2) {
		tellvar(0);
		return 0;
	}
	return set(nargc, nargv, 0);
}

int s_shift(void) {
	int n;

	n = nargc > 1 ? atoi(nargv[1]) : 1;
	while(n > 0 && sargc > 0) {
		n -= 1;
		sargc -= 1;
		sargp += 1;
	}
	return n != 0;
}

int s_times(void) {
	struct tms tb;

	times(&tb);
	ptime(tb.tms_cutime);
	ptime(tb.tms_cstime);
	prints("\n");
	return 0;
}

int s_trap(void) {
	char** vp;
	char*  cp;
	int    err;

	err = 0;
	if(nargc == 1)
		return telltrp();
	vp = ++nargv;
	cp = *vp;
	if(class(cp[0], MDIGI) && (cp[1] == '\0' || (class(cp[1], MDIGI) && cp[2] == '\0')))
		cp = NULL;
	else
		++vp;
	while(*vp) {
		if(class(vp[0][0], MDIGI))
			err |= setstrp(atoi(*vp++), cp);
		else {
			printe("Bad trap: %s", *vp++);
			err |= 1;
		}
	}
	return err;
}

int s_umask(void) {
	if(nargc < 2)
		prints("%03o\n", ufmask);
	else
		umask(ufmask = atoi(nargv[1]));
	return 0;
}

int s_unset(void) {
	int    fflag;
	char** vp;
	int    err;

	fflag = 0;
	err   = 0;
	vp    = nargv + 1;
	if(*vp != NULL && strcmp(*vp, "-f") == 0) {
		fflag = 1;
		++vp;
	} else if(*vp != NULL && strcmp(*vp, "-v") == 0)
		++vp;
	for(; *vp != NULL; vp++) {
		if(fflag) {
			unsetfunc(*vp);
			continue;
		}
		if(namevar(*vp) && index(*vp, '=') == NULL)
			err |= unsetvar(*vp);
		else {
			eillvar(*vp);
			err |= 1;
		}
	}
	return err;
}

int s_wait(void) {
	int f;

	f = (nargc > 1) ? atoi(nargv[1]) : 0;
	if(f > 0)
		f = -f;
	waitc(f);
	return slret;
}

/*
 * Change to given directory.
 * Update global variable CWD accordingly.
 * Return NULL if bad, otherwise full pathname of the directory.
 */
char* cd(char* dir) {
	if(chdir(dir) < 0) {
		printe("%s: bad directory", dir);
		return NULL;
	}
	if(*dir != '/') {
		/*
		 * Find an absolute pathname for the dstack and $CWD.
		 * The directory now in dstack[dstkp] is "." if sh_getwd() failed
		 * for any reason (e.g., the user lacks search permission
		 * down the path to "/", or "." was rm'ed by another process).
		 * Avoid sh_getwd() in this case, it can undo the chdir() above.
		 */
		if((strcmp(dstack[dstkp], ".") == 0) || ((dir = sh_getwd()) == NULL))
			return NULL;
	}
	assnvar("CWD", dir);
	return dir;
}

/*
 * Pop the directory stack and change to the previous stacked directory.
 */
int popd(void) {
	if(dstkp == 0) {
		printe("Directory stack underflow");
		return -1;
	}
	if(dstack[dstkp] != NULL)
		sfree(dstack[dstkp]);
	return (cd(dstack[--dstkp]) == NULL ? -1 : 0);
}

/*
 * Change to given directory and add it to the directory stack.
 */
int pushd(char* dir) {
	if((dir = cd(dir)) == NULL)
		return -1; /* cd failed */
	if(++dstkp >= DSTACKN) {
		--dstkp;
		printe("Directory stack overflow");
		return -1;
	}
	dstack[dstkp] = duplstr(dir, 1);
	return 0;
}

/*
 * The set command.  This is also called from `main' to set
 * options from the command line.  In this case `flag' is
 * set.
 */
int set(int argc, char* argv[], int flag) {
	int   n;
	char* cp;

	if(flag) {
		cflag = 0;
		iflag = 0;
		sflag = 0;
	}
	n = 0;
	if(argc > 0)
		n = 1;
	if(argc > 1 && argv[1][0] == '-') {
		char* fp;

		n++;
		for(cp = &argv[1][1]; *cp; cp++) {
			if((fp = index(shfnams, *cp)) == NULL || (fp += shflags - shfnams) == NULL || (fp != &lgnflag && fp > &xflag && flag == 0))
				printe("-%c: Bad option", *cp);
			else if(fp != &lgnflag)
				*fp = *cp;
		}
		if(cp == &argv[1][1]) {
			vflag = 0;
			xflag = 0;
		}
		if(flag == 0 && argc == 2)
			return errflag;
	} else if(argc > 1 && argv[1][0] == '+') {
		char* fp;

		n++;
		for(cp = &argv[1][1]; *cp; cp++) {
			if((fp = index(shfnams, *cp)) == NULL)
				continue;
			fp += shflags - shfnams;
			if(fp <= &xflag)
				*fp = 0;
		}
		if(flag == 0 && argc == 2)
			return errflag;
	}
	if(errflag)
		return 1;
	if(sargv != NULL)
		vfree(sargv);
	sargv = vdupl(argv);
	sargc = argc - n;
	sargp = sargv + n;
	return 0;
}

/*
 * print the time as XmX.Xs
 * as fixed by Randall.
 */
int ptime(long t) {
	int ticks, tenths, seconds;

	prints("%ldm", t / MINUTE);
	ticks	= t % MINUTE;
	seconds = ticks / SECOND;
	tenths	= (ticks % SECOND + SECOND / 20) / (SECOND / 10);
	if(tenths == 10) {
		tenths = 0;
		seconds++;
	}
	prints("%d.%ds ", seconds, tenths);
}

/* end of sh/exec3.c */
