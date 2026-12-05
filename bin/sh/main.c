/*
 * sh/main.c
 * The Bourne shell.
 * Main program, initialization and miscellaneous routines.
 */

#include <sys/param.h>
#include <stdarg.h>
#include "sh.h"

int prints(char* a1, ...);
int printe(char* a1, ...);

int main(int argc, char* argv[], char* envp[]) {
	sarg0 = argc > 0 ? argv[0] : "";
	fakearg(0, argc, argv, envp);
	if(argc > 0 && argv[0][0] == '-') {
		lgnflag = 1;
		umask(ufmask = 022);
	} else if(argc > 0 && argv[0][0] == '+') {
		dflttrp(IBACK); /* for security, no <Ctrl-C> out of /etc/profile */
		lgnflag = 2;
		umask(ufmask = 022);
	} else {
		umask(ufmask = umask(ufmask));
	}

	if(setjmp(restart) != 0) {
		/* reentry for shell command file execution */
		fakearg(1, nargc, nargv, nenvp);
		argc = nargc;
		argv = nargv;
		envp = nenvp;
		cmdflag++;
		nllflag = 0;
	}

	shpid = getpid();
	initvar(envp);
	cleanup(1, NULL);
	if(set(argc, argv, 1))
		return (1);
	if(cflag) {
		if(sargp[0] == NULL) {
			printe("No string for -c?");
			return (1);
		}
		--sargc;
		session(SARGS, *sargp++);
	} else if(!sflag && !iflag && sargc != 0) {
		sarg0 = *sargp++;
		--sargc;
		if(scmdp == NULL)
			scmdp = sarg0;
		session(SFILE, scmdp);
	} else {
		session(SSTR, stdin);
	}
	cleanup(2, NULL);
	return (slret);
}

/*
 * Make the arg listing of ps come out right.
 *	f == 0, first entry, determine buffer limits.
 *	f != 0, later entry, fill buffer with lies.
 */
void fakearg(int f, int argc, char** argv, char** envp) {
	static char* fbuf;
	static int   nbuf;
	int	     n;

	if(f == 0) {
		fbuf = argv[0];
		nbuf = 0;
		if(envp != NULL && envp[0] != NULL) {
			while(envp[1] != NULL)
				envp += 1;
			nbuf = envp[0] - fbuf + strlen(envp[0]) - 1;
		} else if(argc > 0)
			nbuf = argv[argc - 1] - fbuf + strlen(argv[argc - 1]) - 1;
	} else {
		if(fbuf == NULL || nbuf == 0)
			return;
		n	= 0;
		fbuf[0] = 0;
		while(--argc > 0) {
			argv += 1;
			n += strlen(argv[0]) + 1;
			if(n >= nbuf)
				break;
			strcat(fbuf, argv[0]);
			strcat(fbuf, " ");
		}
		strcat(fbuf, "\1"); /* non-ascii terminator */
	}
}

/*
 * Loop on input.
 */
int session(int t, void* p) {
	SES s;
	int rcode;

	s.s_next = sesp;
	sesp	 = &s;
	s.s_bpp	 = savebuf();

	switch(s.s_type = t) {
	case SARGS:
		s.s_strp = p;
		s.s_flag = 0;
		break;
	case SARGV:
		s.s_argv = (char**)p;
		if((s.s_strp = s.s_argv[0]) == NULL)
			return (0);
		s.s_flag = 0;
		break;
	case SFILE:
		s.s_strp = p;
		if((s.s_ifp = fopen(s.s_strp, "r")) == NULL) {
			ecantopen(s.s_strp);
			return (1);
		}
		s.s_flag = isatty(fileno(s.s_ifp)) && isatty(2);
		break;
	case SSTR:
		s.s_strp = NULL;
		s.s_ifp	 = (FILE*)p;
		s.s_flag = isatty(fileno(s.s_ifp)) && isatty(2);
		break;
	}

	if(s.s_next == NULL) { /* Initial entry */
		if(iflag)
			s.s_flag = iflag;
		else
			iflag = s.s_flag;
		if(lgnflag != 2)
			dflttrp(IRDY); /* allow <Ctrl-C> unless "+sh" */
	}

	/* Loop on input */
	for(;;) {
		rcode = setjmp(s.s_envl);
		switch(rcode) {
		case RSET: /* initial setjmp call */
			switch(lgnflag) {
			case 1: /* - sign invocation */
				lgnflag = 0;
				if(ffind("/etc", "profile", 4))
					session(SFILE, duplstr(strt, 0));
				recover(IPROF);
				if(*vhome && ffind(vhome, ".profile", 4))
					session(SFILE, duplstr(strt, 0));
				break;
			case 2: /* + sign invocation */
				lgnflag = 0;
				if(ffind("/etc", "profile", 4))
					session(SFILE, duplstr(strt, 0));
				recover(IPROF);
				dflttrp(IRDY); /* allow <Ctrl-C> in SHELL */
				return exshell(findvar("SHELL"));
			}
			checkmail();
			comflag = 1;
			errflag = 0;
			recover(IRDY);
			freebuf(s.s_bpp);
			s.s_bpp = savebuf();
			if(yyparse() != 0)
				syntax();
		case REOF:
			recover(IRDY);
			break;
		case RCMD:
			recover(IRDY);
			s.s_con = NULL;
			command(s.s_node);
			if((tflag && tflag++ >= 2))
				break;
			continue;
		case RERR:
			recover(IRDY);
			if(!errflag)
				syntax();
			if(!iflag || (tflag && tflag++ >= 2))
				break;
			continue;
		case RINT:
			if(s.s_next != NULL) {
				sesp = s.s_next;
				reset(RINT);
				NOTREACHED;
			}
			prpflag = 2;
			if(!iflag || (tflag && tflag++ >= 2))
				break;
			continue;
		case RUEXITS:
		case RUABORT:
			if(s.s_next != NULL) {
				sesp = s.s_next;
				reset(rcode);
				NOTREACHED;
			}
			if(rcode == RUEXITS || !iflag || (tflag && tflag++ >= 2))
				break;
			continue;
		case RNOSBRK:
		case RSYSER:
		case RBRKCON:
		case RNOWAY:
		default:
			if(s.s_next != NULL)
				break;
			if(!iflag || (tflag && tflag++ >= 2))
				break;
			continue;
		}
		break;
	}
	freebuf(s.s_bpp);
	if(s.s_type == SFILE && s.s_ifp != NULL)
		fclose(s.s_ifp);
	if(s.s_next == NULL) {
		sigintr(0);
		recover(IRDY);
	}
	sesp = s.s_next;
	return (slret);
}

int reset(int f) {
	longjmp(sesp->s_envl, f);
	NOTREACHED;
}

/*
 * Kludge cleanup.
 */
int cleanup(int flag, char* file) {
	static char* files[8];
	static int   nfiles = 0;
	char**	     pp;

	if(flag) {
		for(pp = files; pp < files + 8; pp += 1)
			if(*pp != NULL) {
				if(flag == 2)
					unlink(*pp);
				sfree(*pp);
				*pp = NULL;
			}
		nfiles = 0;
	} else {
		pp = files + nfiles;
		if(*pp != NULL) {
			unlink(*pp);
			sfree(*pp);
		}
		*pp    = duplstr(file, 1);
		nfiles = (nfiles + 1) & 7;
	}
}

/*
 * Return the current working directory.
 */
char* sh_getwd(void) {
	static char path[PATH_MAX];

	return getcwd(path, sizeof path);
}

/*
 * Make a temp file name.
 */
char* shtmp(void) {
	static char tmpfile[] = "/tmp/shXXXXXX";
	static int  tmpflag   = 0;

	sprintf(tmpfile + 6, "%05d%c", shpid, (tmpflag++ % 26) + 'a');
	return (tmpfile);
}

/*
 * Print formatted.
 */
/*
int printv(char **av)
{
	while (*av) prints("\t%s\n", *av++);
}
*/

int prints(char* a1, ...) {
	va_list ap;

	va_start(ap, a1);
	vfprintf(stderr, a1, ap);
	va_end(ap);
	return 0;
}

/*
 * Make a core dump in /tmp and longjmp back to session -
 *	there's a possibility we'll die horribly.
 */
int panic(int i) {
#ifdef PARANOID
	int f;

	if((f = fork()) == 0) {
		abort();
		NOTREACHED;
	}
	waitc(f);
#endif
	printe("Internal shell assertion %d failed", i);
	reset(RNOWAY);
	NOTREACHED;
}

/*
 * Print out an error message.
 */
int printe(char* a1, ...) {
	va_list ap;

	errflag += 1;
	if(!noeflag) {
		va_start(ap, a1);
		vfprintf(stderr, a1, ap);
		va_end(ap);
		fputc('\n', stderr);
	}
	return 0;
}

/*
 * Some familiar errors.
 */
int ecantopen(char* s) {
	printe("Cannot open %s", s);
}
int ecantfind(char* s) {
	printe("Cannot find %s", s);
}
int e2big(char* s) {
	printe("File to big to execute: %s", s);
}
int ecantmake(char* s) {
	printe("Cannot create %s", s);
}
int emisschar(int c) {
	printe("Missing `%c'", c);
}
int ecantfdop(void) {
	printe("Fdopen failed");
}
int enotdef(char* s) {
	printe("Cannot find variable %s", s);
}
int eillvar(char* s) {
	printe("Illegal variable name: %s", s);
}
int eredir(void) {
	printe("Illegal redirection");
}
int etoolong(void) {
	if(errflag == 0)
		printe("Argument too long: %.*s", STRSIZE, strt);
	else
		errflag += 1;
	return 0;
}

/*
 * Don't print out an error message.
 */
void yyerror(char* msg) {
}

/*
 * print out the prompt given the prompt to write
 */
int prompt(char* vps) {
	prints("%s", vps);
#if RSX
	fflush(stdout);
#endif
}

/*
 * Syntax error message - print line number and file if
 *	not interactive.
 */
int syntax(void) {
	if(sesp->s_type == SFILE) {
		if(feof(sesp->s_ifp))
			printe("%s: Syntax error at EOF", sesp->s_strp);
		else
			printe("%s: Syntax error in line %d", sesp->s_strp, yyline);
	} else
		printe("Syntax error");
}

/* end of sh/main.c */
