/*
 * prototypes for PD-KSH
 * originally generated using "cproto.c 3.5 92/04/11 19:28:01 cthuang "
 * $Id: proto.h,v 1.1 1992/04/25 08:29:02 sjg Exp $
 */

/* alloc.c */
Area* ainit(Area* ap);
void  afreeall(Area* ap);
void* alloc(size_t size, Area* ap);
void* aresize(void* ptr, size_t size, Area* ap);
void  afree(void* ptr, Area* ap);
/* c_ksh.c */
int c_hash(char** wp);
int c_cd(char** wp);
int c_print(char** wp);
int c_whence(char** wp);
int c_typeset(char** wp);
int c_alias(char** wp);
int c_unalias(char** wp);
int c_let(char** wp);
int c_jobs(char** wp);
int c_fgbg(char** wp);
int c_kill(char** wp);
int c_bind(char** wp);
/* c_sh.c */
int  c_label(char** wp);
int  c_shift(char** wp);
int  c_umask(char** wp);
int  c_dot(char** wp);
int  c_wait(char** wp);
int  c_read(char** wp);
int  c_eval(char** wp);
int  c_trap(char** wp);
void setsig(struct trap* p, void (*f)(int));
int  c_return(char** wp);
int  c_brkcont(char** wp);
int  c_exit(char** wp);
int  c_set(char** wp);
int  c_unset(char** wp);
int  c_ulimit(char** wp);
int  c_times(char** wp);
int  timex(struct op* t, int f);
int  c_exec(char** wp);
int  c_builtin(char** wp);
/* c_test.c */
int c_test(char** wp);
int oexpr(int n);
int aexpr(int n);
int nexpr(int n);
int primary(int n);
int filstat(char* nm, int mode);
int t_lex(char* s);
int newerf(char* f1, char* f2);
int olderf(char* f1, char* f2);
int equalf(char* f1, char* f2);
/* do_ulimit.c */
int do_ulimit(char* a1, char* a2);
/* edit.c */
int    x_read(int fd, char* buf, size_t len);
int    x_getc(void);
void   x_flush(void);
void   x_adjust(void);
void   x_putc(int c);
void   x_puts(char* s);
void   x_init(void);
bool_t x_mode(bool_t onoff);
int    promptlen(char* cp);
int    init_editmode(void);
/* emacs.c */
int   x_emacs(char* buf, size_t len);
void  x_redraw(int limit);
void  x_bind(char* a1, char* a2, int macro);
void  x_init_emacs(void);
void  x_emacs_keys(int erase, int kill, int werase, int intr, int quit);
char* x_lastcp(void);
/* eval.c */
char*  substitute(char const* cp, int f);
char** eval(char** ap, int f);
char*  evalstr(char* cp, int f);
/* exec.c */
int	    execute(struct op* t, volatile int flags);
int	    shcomexec(char** wp);
int	    define(char* name, struct op* t);
int	    builtin(char* name, int (*func)(char**));
struct tbl* findcom(char* name, int insert);
int	    flushcom(int all);
char*	    search(char* name, char* path, int mode);
/* expr.c */
void evalerr(char* err);
long evaluate(const char* expr);
/* getopts.c */
void resetopts(void);
int  c_getopts(char** wp);
/* history.c */
int    c_fc(char** wp);
void   histbackup(void);
void   histsave(char* cmd);
char** histget(char* str);
char*  histrpl(char* s, char* pat, char* rep, int global);
void   hist_init(Source* s);
void   hist_finish(void);
char** histpos(void);
int    histN(void);
int    histnum(int n);
char*  findhist(int start, int fwd, char* str);
/* io.c */
int	     errorf(const char* fmt, ...);
int	     shellf(const char* fmt, ...);
void	     fopenshf(int fd);
void	     flushshf(int fd);
int	     savefd(int fd);
FILE*	     savefile(FILE* f);
void	     restfd(int fd, int ofd);
void	     openpipe(int* pv);
void	     closepipe(int* pv);
struct temp* maketemp(Area* ap);
/* jobs.c */
void j_init(void);
void j_exit(void);
void j_change(void);
int  exchild(struct op* t, int flags);
int  waitlast(void);
int  j_reapchld(void);
int  j_reap(void);
int  waitfor(int job);
void j_kill(int job, int sig);
int  j_resume(int job, int bg);
void j_jobs(void);
void j_notify(void);
int  j_lookup(char* cp);
int  j_stopped(void);
/* lex.c */
int	yylex(int cf);
int	gethere(void);
void	yyerror(const char* msg);
Source* pushs(int type);
int	pprompt(char* cp);
/* mail.c */
void mcheck(void);
void mbset(char* p);
void mpset(char* mptoparse);
void mprint(void);
/* main.c */
int  main(int argc, char** argv, char** envp);
int  include(char* name);
int  shell(Source* s);
void leave(int rv);
int  error(void);
int  unwind(void);
int  newenv(int type);
int  quitenv(void);
void aerror(Area* ap, const char* msg);
/* misc.c */
void  setctypes(/* const */ char* s, int t);
void  initctypes(void);
char* ulton(unsigned long n, int base);
char* strsave(char* s, Area* ap);
int   option(const char* n);
char* getoptions(void);
void  printoptions(void);
int   getn(char* as);
char* strerror(int i);
int   gmatch(char* s, char* p);
void  qsortp(void** base, size_t n, int (*f)(void*, void*));
void  qsort1(void** base, void** lim, int (*f)(void*, void*));
int   xstrcmp(void* p1, void* p2);
void  cleanpath(char* pwd, char* dir, char* clean);
/* syn.c */
int	   yyparse(void);
int	   keywords(void);
struct op* compile(Source* s);
/* table.c */
unsigned int hash(char* n);
void	     tinit(struct table* tp, Area* ap);
struct tbl*  tsearch(struct table* tp, char* n, unsigned int h);
struct tbl*  tenter(struct table* tp, char* n, unsigned int h);
void	     tdelete(struct tbl* p);
void	     twalk(struct table* tp);
struct tbl*  tnext(void);
struct tbl** tsort(struct table* tp);
/* trace.c */
/* trap.c */
Trap* gettrap(char* name);
void  trapsig(int i);
int   runtraps(void);
void  runtrap(Trap* p);
void  cleartraps(void);
void  ignoresig(int i);
void  restoresigs(void);
/* tree.c */
void	   ptree(struct op* t, FILE* f);
int	   pioact(FILE* f, struct ioword* iop);
int	   fptreef(FILE* f, char* fmt, ...);
int	   snptreef(char* s, int n, char* fmt, ...);
void	   vfptreef(FILE* f, char* fmt, va_list va);
struct op* tcopy(struct op* t, Area* ap);
char*	   wdcopy(char* wp, Area* ap);
char*	   wdscan(char* wp, int c);
void	   tfree(struct op* t, Area* ap);
/* var.c */
void	    newblock(void);
void	    popblock(void);
struct tbl* global(char* n);
struct tbl* local(char* n);
char*	    strval(struct tbl* vp);
long	    intval(struct tbl* vp);
void	    setstr(struct tbl* vq, char* s);
struct tbl* strint(struct tbl* vq, struct tbl* vp);
void	    setint(struct tbl* vq, long n);
int	    import(char* thing);
struct tbl* typeset(char* var, int set, int clr);
void	    unset(struct tbl* vp);
int	    isassign(char* s);
char**	    makenv(void);
/* version.c */
/* vi.c */
void   vi_reset(char* buf, int len);
int    vi_hook(int ch);
int    save_cbuf(void);
int    restore_cbuf(void);
int    x_vi(char* buf, size_t len);
int    getch(void);
char** globstr(char* stuff);
