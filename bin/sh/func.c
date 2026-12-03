/*
 * sh/func.c
 * Bourne shell.
 * Shell functions.
 */

#include "sh.h"

/*
 * Node copy map.
 */
typedef struct copy {
	struct copy* c_next; /* Pointer to next */
	NODE*	     c_old;  /* Old node */
	NODE*	     c_new;  /* New node */
} COPY;

static int   strnode(int t);
static NODE* copynod(NODE* op, COPY** cpp);
static void  freenod(NODE* np, COPY** cpp);
static void  freecopy(COPY* cp);
static void  freefunc(FUNC* fp);

/*
 * Find a function.
 */
FUNC* findfunc(char* cp) {
	FUNC* fp;

	for(fp = funcp; fp; fp = fp->f_next)
		if(strcmp(cp, fp->f_name) == 0)
			break;
	return (fp);
}

/*
 * Define a function.  The body is copied out of the parse buffer,
 * which is freed after the command completes.
 */
FUNC* deffunc(char* np, NODE* body) {
	FUNC** fpp;
	FUNC*  fp;
	FUNC*  ofp;
	COPY*  cp;

	ofp = NULL;
	for(fpp = &funcp; (ofp = *fpp) != NULL; fpp = &ofp->f_next)
		if(strcmp(np, ofp->f_name) == 0) {
			*fpp = ofp->f_next;
			break;
		}
	if(ofp != NULL) {
		if(ofp->f_active)
			ofp->f_del = 1;
		else
			freefunc(ofp);
	}
	cp	     = NULL;
	fp	     = (FUNC*)salloc(sizeof(FUNC));
	fp->f_name   = duplstr(np, 1);
	fp->f_body   = copynod(body, &cp);
	fp->f_active = 0;
	fp->f_del    = 0;
	fp->f_next   = funcp;
	funcp	     = fp;
	freecopy(cp);
	return (fp);
}

/*
 * Remove a function.
 */
int unsetfunc(char* cp) {
	FUNC** fpp;
	FUNC*  fp;

	for(fpp = &funcp; (fp = *fpp) != NULL; fpp = &fp->f_next)
		if(strcmp(cp, fp->f_name) == 0) {
			*fpp = fp->f_next;
			if(fp->f_active)
				fp->f_del = 1;
			else
				freefunc(fp);
			break;
		}
	return (0);
}

/*
 * Execute a function.  Positional parameters are replaced for the
 * duration of the call, and redirections are undone on return.
 */
int callfunc(FUNC* fp, char** iovp) {
	char** iopp;
	char*  io;
	int    i, u1;
	int    svfd[10];
	int    svargc;
	char** svargp;
	CON*   svcon;
	int    ret;

	for(i = 0; i < 10; i++)
		svfd[i] = -2;
	for(iopp = iovp; iopp && (io = *iopp) != NULL; iopp++) {
		if(class(*io, MDIGI))
			u1 = *io - '0';
		else
			u1 = *io == '<' ? 0 : 1;
		if(u1 < 10 && svfd[u1] == -2)
			svfd[u1] = fcntl(u1, F_DUPFD, 10);
	}
	svargc = sargc;
	svargp = sargp;
	svcon  = sesp->s_con;
	if(redirect(iovp) < 0)
		slret = 1;
	else {
		sargc = nargc - 1;
		sargp = nargv + 1;
		fp->f_active += 1;
		slret = command(fp->f_body);
		fp->f_active -= 1;
	}
	ret	    = slret;
	sargc	    = svargc;
	sargp	    = svargp;
	sesp->s_con = svcon;
	for(i = 0; i < 10; i++) {
		if(svfd[i] == -2)
			continue;
		if(svfd[i] < 0)
			close(i);
		else {
			dup2(svfd[i], i);
			close(svfd[i]);
		}
	}
	if(fp->f_active == 0 && fp->f_del)
		freefunc(fp);
	return (ret);
}

/*
 * Does this node hold a string?
 */
static int strnode(int t) {
	switch(t) {
	case NARGS:
	case NASSG:
	case NIORS:
	case NFOR:
	case NCASE:
	case NCASE3:
	case NFUNC:
		return (1);
	}
	return (0);
}

/*
 * Copy a node tree.  Nodes are shared in the copy to preserve the
 * loops in for, while, and case trees.
 */
static NODE* copynod(NODE* op, COPY** cpp) {
	COPY* cp;
	NODE* np;

	if(op == NULL)
		return (NULL);
	for(cp = *cpp; cp; cp = cp->c_next)
		if(cp->c_old == op)
			return (cp->c_new);
	np	   = (NODE*)salloc(sizeof(NODE));
	cp	   = (COPY*)salloc(sizeof(COPY));
	cp->c_old  = op;
	cp->c_new  = np;
	cp->c_next = *cpp;
	*cpp	   = cp;
	np->n_type = op->n_type;
	if(strnode(op->n_type))
		np->n_strp = op->n_strp ? duplstr(op->n_strp, 1) : NULL;
	else
		np->n_auxp = copynod(op->n_auxp, cpp);
	np->n_next = copynod(op->n_next, cpp);
	return (np);
}

/*
 * Free a node tree which was copied for a function.
 */
static void freenod(NODE* np, COPY** cpp) {
	COPY* cp;

	if(np == NULL)
		return;
	for(cp = *cpp; cp; cp = cp->c_next)
		if(cp->c_old == np)
			return;
	cp	   = (COPY*)salloc(sizeof(COPY));
	cp->c_old  = np;
	cp->c_new  = NULL;
	cp->c_next = *cpp;
	*cpp	   = cp;
	if(strnode(np->n_type)) {
		if(np->n_strp)
			sfree(np->n_strp);
	} else
		freenod(np->n_auxp, cpp);
	freenod(np->n_next, cpp);
	sfree((char*)np);
}

/*
 * Free a function.
 */
static void freefunc(FUNC* fp) {
	COPY* cp;

	cp = NULL;
	freenod(fp->f_body, &cp);
	freecopy(cp);
	sfree(fp->f_name);
	sfree((char*)fp);
}

/*
 * Free a copy map.
 */
static void freecopy(COPY* cp) {
	COPY* np;

	while(cp) {
		np = cp->c_next;
		sfree((char*)cp);
		cp = np;
	}
}

/* end of sh/func.c */
