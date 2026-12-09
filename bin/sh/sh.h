/*
 * sh/sh.h
 * Bourne shell.
 * Header file.
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <setjmp.h>
#include <string.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <paths.h>
#include <limits.h>

#define STRSIZE 2000 /* Maximum length of single token */
#define IALSIZE 8    /* Initial argument list size */
#define DSTACKN 30   /* Directory stack depth */
#ifndef DIRSIZ
#define DIRSIZ 256 /* Maximum directory entry name size */
#endif
#ifndef VERSION
#define VERSION "unknown"
#endif
#define NOTREACHED abort()

/*
 * Masks for looking up lextab.
 */
#define MNQUO 0001	      /* Special in argument */
#define MDQUO 0002	      /* Special in double quotes */
#define MHERE 0004	      /* Special in here document */
#define MRVAR (MBVAR | MDIGI) /* Valid in regular variable name */
#define MSVAR 0010	      /* Valid in special variable name */
#define MDIGI 0020	      /* Is an ascii digit */
#define MBVAR 0040	      /* Valid 1st char in regular var name */
#define MNAME 0100	      /* Does not start a name */
#define MGLOB 0200	      /* Must call glob */

/*
 * Determine if a character is a member of the given class.
 * (This depends of the fact that EOF == -1).
 */
#define class(c, m) (c <= 0177 && (lextab[1 + c] & m))

/*
 * Types of nodes.
 */
#define NNULL  0  /* Null */
#define NFOR   1  /* For */
#define NCASE  2  /* Case */
#define NWHILE 3  /* While */
#define NUNTIL 4  /* Until */
#define NIF    5  /* If */
#define NELSE  6  /* Else */
#define NCOMS  7  /* Command sequence */
#define NLIST  8  /* Command list */
#define NBACK  9  /* Background process */
#define NPIPE  10 /* Pipe */
#define NPARN  11 /* New shell */
#define NBRAC  12 /* Command group */
#define NANDF  13 /* Logical and operator */
#define NORF   14 /* Logical or operator */
#define NARGS  15 /* Argument string */
#define NIORS  16 /* Redirection of io */
#define NASSG  17 /* Assignment keyword */
#define NFOR2  18 /* Second part for, in list scan */
#define NCASE2 19 /* Second part case, command */
#define NCASE3 20 /* Third part case, pattern */
#define NCTRL  21 /* Control statement in list */
#define NRPIPE 22 /* Named pipe for read */
#define NWPIPE 23 /* Named pipe for write */
#define NFUNC  24 /* Function definition */

/*
 * Node.
 */
typedef struct node {
	int	     n_type; /* Type of node */
	struct node* n_next; /* Pointer to next */
	union {
		struct node* nu_auxp; /* Auxiliary pointer */
		char*	     nu_strp; /* Pointer to string */
	} n_u;
} NODE;
#define n_auxp n_u.nu_auxp
#define n_strp n_u.nu_strp

/*
 * Flags in variables.
 */
#define VEXP 001 /* Variable is exported */
#define VRDO 002 /* Read only */
#define VSET 004 /* Variable is used by shell */

/*
 * Enviroment list and variable structure.
 */
typedef struct var {
	int	    v_flag; /* Flags */
	struct var* v_next; /* Pointer to next entry */
	char*	    v_strp; /* Pointer to string */
} VAR;

/*
 * Shell function structure.
 */
typedef struct func {
	struct func* f_next;   /* Pointer to next entry */
	char*	     f_name;   /* Function name */
	NODE*	     f_body;   /* Function body */
	int	     f_active; /* Number of active calls */
	int	     f_del;    /* Delete when inactive */
} FUNC;

/*
 * Buffer structure.
 */
typedef struct buf {
	struct buf* b_next; /* Pointer to next */
	int	    b_size; /* Size of buffer */
} BUF;

/*
 * Per executing command data structure.
 * Used for break/continue.
 */
typedef struct con {
	struct con* c_next; /* Pointer to next */
	NODE*	    c_node; /* Node which created this control */
	BUF**	    c_bpp;  /* Current free buffer */
	jmp_buf	    c_envl; /* Enviroment list */
} CON;

/*
 * Session types.
 */
#define SINIT 0 /* Initial session */
#define SARGS 1 /* String */
#define SARGV 2 /* Vector of strings */
#define SFILE 3 /* File name */
#define SSTR  4 /* Open stream */

/*
 * Per session information structure.
 */
typedef struct ses {
	struct ses* s_next;
	int	    s_type;
	int	    s_flag;
	NODE*	    s_node;
	CON*	    s_con;
	BUF**	    s_bpp;
	jmp_buf	    s_envl;
	char*	    s_strp;
	char**	    s_argv;
	FILE*	    s_ifp;
} SES;

/*
 * Session long jump codes
 */
#define RSET	0  /* Initial setjmp call */
#define REOF	1  /* parse matched start */
#define RCMD	2  /* parse matched command line */
#define RERR	3  /* parse matched error */
#define RINT	4  /* Interrupt recovery */
#define RNOSBRK 5  /* no more memory from alloc */
#define RSYSER	6  /* system returned -1 */
#define RUABORT 7  /* user requested error abort */
#define RUEXITS 8  /* user requested exit command */
#define RBRKCON 9  /* break or continue beyond program */
#define RNOWAY	10 /* Shell assertion failed */

/*
 * Interrupt recovery and set contexts.
 * Used to determine recovery action and default signals.
 */
#define IRDY  0 /* In session */
#define ILEX  1 /* Parse in progress */
#define ICMD  2 /* Prior to next command execution */
#define IEVAL 3 /* Command evaluation in progress */
#define IBACK 4 /* Background process */
#define IFORK 5 /* Child after fork */
#define IPROF 6 /* Reading /etc/profile for login */

/*
 * Evaluation contexts.
 */
#define EWORD 0 /* Evaluate $N, `cmd`, strip quotes */
#define EHERE 1 /* Evaluate $N, `cmd`, ignore quotes */
#define EARGS 2 /* Evaluete $N, `cmd`, strip quotes, *?[, blanks */
#define EPATT 3 /* Evaluate for pattern match */

/*
 * Global variables.
 *	Run time and set time flags.
 */
extern char shflags[]; /* Flag array */
extern char shfnams[]; /* Flag name array */

#define eflag shflags[0] /* Exit on non-zero status */
#define kflag shflags[1] /* All assignments into environ */
#define nflag shflags[2] /* Do not execute commands */
#define pflag shflags[3] /* Unknown */
#define tflag shflags[4] /* Exit after read/exec one command */
#define uflag shflags[5] /* Unset variables are errors */
#define vflag shflags[6] /* Print input as read */
#define xflag shflags[7] /* Print commands as executed */

#define cflag shflags[8]  /* Execute argument as command */
#define iflag shflags[9]  /* Be interactive shell */
#define rflag shflags[10] /* Restricted shell */
#define sflag shflags[11] /* input<&0, output>&2 */

#define lgnflag shflags[12] /* Login shell */
#define no1flag shflags[13] /* Invoked shell */
#define bckflag shflags[14] /* Background process */
#define nllflag shflags[15] /* Forked shell */
#define cmdflag shflags[16] /* Command file processor */

/* Shell status housekeeping */
extern jmp_buf restart; /* Restart execution context */
extern int     sargc;	/* Argument count to shell */
extern char*   sarg0;	/* Name shell called with */
extern char**  sargv;	/* Argument vector to shell */
extern char**  senvp;	/* Environment vector to shell */
extern char**  sargp;	/* Current argument to shell */
extern char*   scmdp;	/* Path/filename of command file */
extern int     nargc;	/* New argument count, for command */
extern char**  nargv;	/* New argument vector, for command */
extern char**  nenvp;	/* New environment, for command */
extern char**  niovp;	/* Io redirection, for command */
extern NODE*   nctlp;	/* Control node, for command */
extern SES*    sesp;	/* Current session structure */
extern int     yyline;	/* Yacc command line counter */
extern int     shpid;	/* Shell's process id */
extern int     slret;	/* Exit status of last command */
extern int     sback;	/* Pid of last background command */
extern int     spipe;	/* Pid of last pipe process */
extern int     ufmask;	/* File creation mask */
/* Other internal flags. */
extern int comflag;  /* Command line is complete?? */
extern int errflag;  /* Set by call to printe */
extern int keyflag;  /* Look for keyword in next word */
extern int noeflag;  /* Turn off errors */
extern int prpflag;  /* Do prompt before next read */
extern int readflag; /* Doing read command? */
/* Parameters used by shell. */
extern char* vhome;  /* Home directory */
extern char* vpath;  /* Search pathname */
extern char* vmail;  /* Mail file */
extern char* vps1;   /* Prompt string 1 */
extern char* vps2;   /* Prompt string 2 */
extern char* vifs;   /* Internal field seperators */
extern char* vshell; /* Shell to use */
/* Shell data */
extern char  strt[STRSIZE];   /* String buffer */
extern char* strp;	      /* Pointer in string buffer */
extern VAR*  varp;	      /* Pointer to shell variables */
extern FUNC* funcp;	      /* Pointer to shell functions */
extern char* dstack[DSTACKN]; /* Directory stack */
extern int   dstkp;	      /* Directory stack pointer */

/* Tables */
extern char lextab[]; /* Character type table */

/*
 * Functions.
 */
extern char*  duplstr(char* cp0, int f);
extern char** makargl(void);
extern char** addargl(char** app, char* sp);
extern BUF**  savebuf(void);
extern int    freebuf(BUF** bpp);
extern char*  balloc(int n);
extern char*  salloc(int n);
extern void   sfree(char* cp);
extern void   vfree(char** vecp);
extern char** vdupl(char** vecp);
extern int    eval(char* cp, int f);
extern void   variable(void);
extern void   special(int n);
extern void   graves(void);
extern void   add_char(int c);
extern void   add_quoted(int c);
extern void   add_arg(int c);
extern void   end_arg(void);
extern int    evalhere(int u2);
extern int    command(NODE* np);
extern int    comscom(NODE* np);
extern FUNC*  findfunc(char* cp);
extern FUNC*  deffunc(char* np, NODE* body);
extern int    unsetfunc(char* cp);
extern int    callfunc(FUNC* fp, char** iovp);
extern int    puta(int n, char* p);
extern int    pipecoms(NODE* np);
extern char*  skipredir(char* s);
extern int    waitc(int pid);
extern int    clone(void);
extern int    pipeline(int* pv);
extern int    flexec(void);
extern int    redirect(char** iovp);
#ifdef NAMEPIPE
extern void npipe(NODE* np);
#endif
extern int	     ffind(char* paths, char* file, int mode);
extern int	     exshell(VAR* vp);
extern void	     checkmail(void);
extern int	     shinline(void);
extern int	     ihash(char* cp);
extern int	     s_colon(void);
extern int	     s_dot(void);
extern int	     s_break(void);
extern int	     s_cd(void);
extern int	     s_dirs(void);
extern int	     s_eval(void);
extern int	     s_exec(void);
extern int	     s_exit(void);
extern int	     s_export(void);
extern int	     s_login(void);
extern int	     s_popd(void);
extern int	     s_pushd(void);
extern int	     s_read(void);
extern int	     s_set(void);
extern int	     s_shift(void);
extern int	     s_times(void);
extern int	     s_trap(void);
extern int	     s_umask(void);
extern int	     s_unset(void);
extern int	     s_wait(void);
extern char*	     cd(char* dir);
extern int	     popd(void);
extern int	     pushd(char* dir);
extern int	     set(int argc, char* argv[], int flag);
extern int	     ptime(long t);
extern int	     glob1(char* args);
extern int	     nmcmp(const void* cpp1, const void* cpp2);
extern int	     glob2(char* patt, int nsep, char* suff);
extern int	     match(char* pp, char* sp);
extern struct nmlst* newnm(struct nmlst* olst, char* name);
extern int	     mksep(char* cp, int ns);
extern void	     newarg(char* p, int f);
extern char*	     gany(char* s);
extern int	     strip(char* s);
extern int	     dopen(char* p);
extern char*	     dread(void);
extern int	     yylex(void);
extern int	     isnext(int c, int t1);
extern int	     lexname(void);
extern int	     lexiors(int c1);
extern int	     collect(int ec, int f);
extern int	     getn(void);
extern int	     ungetn(int c);
extern void	     fakearg(int f, int argc, char** argv, char** envp);
extern int	     session(int t, void* p);
extern int	     reset(int f);
extern int	     cleanup(int flag, char* file);
extern char*	     shtmp(void);
extern int	     prints(char* a1, ...);
extern int	     panic(int i);
extern int	     printe(char* a1, ...);
extern int	     ecantopen(char* s);
extern int	     ecantfind(char* s);
extern int	     e2big(char* s);
extern int	     ecantmake(char* s);
extern int	     emisschar(int c);
extern int	     ecantfdop(void);
extern int	     enotdef(char* s);
extern int	     eillvar(char* s);
extern int	     eredir(void);
extern int	     etoolong(void);
extern void	     yyerror(char* msg);
extern int	     prompt(char* vps);
extern int	     syntax(void);
extern int	     dflttrp(int context);
extern int	     deftrp(int sig, void (*def)(int));
extern int	     telltrp(void);
extern int	     setstrp(int sig, char* actp);
extern void	     sigintr(int sig);
extern int	     recover(int context);
extern int	     initvar(char** envp);
extern int	     namevar(char* np);
extern VAR*	     findvar(char* cp);
extern char*	     convvar(VAR* vp);
extern VAR*	     assnvar(char* np, char* cp);
extern VAR*	     setsvar(char* cp);
extern int	     unsetvar(char* cp);
extern int	     setsint(char* np);
extern VAR*	     flagvar(char* cp, int f);
extern int	     setsexp(char* np);
extern int	     vareq(char* cp1, char* cp2);
extern int	     tellvar(int f);
extern char**	     envlvar(char** envp);
extern VAR*	     vnode(int f, char* s, VAR* n);
extern NODE*	     node(int type, void* auxp, NODE* next);
extern int	     yyparse(void);
extern int	     keyflush(void);
extern int	     keypop(void);
extern int	     keypush(void);
extern char*	     sh_getwd(void);
#define index(cp, c)  strchr((cp), (c))
#define rindex(cp, c) strrchr((cp), (c))

/* end of sh/sh.h */
