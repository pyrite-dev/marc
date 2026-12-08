/*
 * sh/var.c
 * Bourne shell.
 * Variables.
 */

#include "sh.h"

VAR* vnode(int, char*, VAR*);

/*
 * Initial variable list.
 */

/*
 * Initialize variables.
 *	Clear the list, if any; reset initial values, and initialize
 *	the environment.
 */
int initvar(char** envp) {
	char** nvp;
	char*  wd;
	static struct initvals {
		int   i_flag;
		char* i_name;
	} initvals[] = {
	    VSET, "IFS= \t\n",
	    VSET, "PS2=> ",
	    VSET, "PS1=$ ",
	    VSET, "MAIL=",
	    VSET, "PATH=:/bin:/usr/bin",
	    VSET, "HOME=",
	    VSET, "CWD=",
	    VSET, "VERSION=" VERSION,
	    0, NULL};
	static char lasterror[] = "LASTERROR";

	if(varp) {
		VAR *vp, *tvp;

		for(vp = varp; tvp = vp;) {
			vp = vp->v_next;
			sfree(tvp->v_strp);
			sfree((char*)tvp);
		}
		varp = NULL;
	}

	{
		struct initvals* ivp;

		for(ivp = initvals; ivp->i_name != NULL; ivp += 1)
			flagvar(ivp->i_name, ivp->i_flag);

		if(getuid() == 0) flagvar("PS1=# ", VSET);
	}
	senvp = envp;
	for(nvp = senvp; nvp && *nvp != NULL;)
		setsvar(*nvp++);
	if(findvar(lasterror) == NULL)
		flagvar(lasterror, VEXP);
	if(findvar("CWD") == NULL)
		flagvar("CWD", VEXP);
	if((wd = sh_getwd()) == NULL)
		wd = ".";		     /* sh_getwd() failed */
	dstack[dstkp] = wd = duplstr(wd, 1); /* to dstack */
	assnvar("CWD", wd);		     /* and to $CWD */
}

/*
 * Make sure the given variable name is valid.
 * Only user settable names are accepted.
 */
int namevar(char* np) {
	int   c;
	char* cp;

	cp = np;
	if(class(*cp, MBVAR)) {
		do c = *cp++;
		while(class(c, MRVAR));
		if(c == '\0' || c == '=')
			return (1);
	}
	return (0);
}

/*
 * Return a pointer to the given variable.
 */
VAR* findvar(char* cp) {
	VAR* vp;

	for(vp = varp; vp; vp = vp->v_next)
		if(vareq(cp, vp->v_strp))
			break;
	return (vp);
}

/*
 * Given a variable pointer, return a pointer to a string
 * containing the value.
 */
char* convvar(VAR* vp) {
	char* cp;

	cp = vp->v_strp;
	for(;;) {
		if(*cp == '\0')
			return (NULL);
		if(*cp++ == '=')
			return (cp);
	}
}

/*
 * Assign a value to the given shell variable.
 */
VAR* assnvar(char* np, char* cp) {
	char* dp;

	dp = strt;
	while(*np != '\0' && dp < strt + STRSIZE - 2)
		*dp++ = *np++;
	*dp++ = '=';
	while(*cp != '\0' && dp < strt + STRSIZE - 1)
		*dp++ = *cp++;
	*dp = '\0';
	return (setsvar(strt));
}

/*
 * Set the given shell variable.
 */
VAR* setsvar(char* cp) {
	VAR* vp;

#ifdef VERBOSE
	if(xflag)
		prints("<%d> setsvar(%s)\n", getpid(), cp);
#endif
	if((vp = findvar(cp)) == NULL)
		vp = varp = vnode(0, NULL, varp);
	if(vp->v_flag & VRDO) {
		printe("Cannot set %s", cp);
		return (NULL);
	}
	sfree(vp->v_strp);
	vp->v_strp = duplstr(cp, 1);
	if(vp->v_flag & VSET)
		setsint(vp->v_strp);
	return (vp);
}

/*
 * Unset the given shell variable.
 */
int unsetvar(char* cp) {
	VAR** vpp;
	VAR*  vp;

	for(vpp = &varp; (vp = *vpp) != NULL; vpp = &vp->v_next)
		if(vareq(cp, vp->v_strp))
			break;
	if(vp == NULL)
		return (0);
	if(vp->v_flag & VRDO) {
		printe("Cannot unset %s", cp);
		return (1);
	}
	if(vp->v_flag & VSET) {
		strt[0] = '\0';
		strcat(strt, cp);
		strcat(strt, "=");
		setsvar(strt);
		vp->v_flag &= ~VEXP;
		setsexp(vp->v_strp);
		return (0);
	}
	setsexp(vp->v_strp);
	*vpp = vp->v_next;
	sfree(vp->v_strp);
	sfree((char*)vp);
	return (0);
}

/*
 * Set the internal variable to the shell variable.
 */
int setsint(char* np) {
	char* cp;
	static struct intsvals {
		char*  j_name;
		char** j_save;
	} intsvals[] = {
	    "HOME", &vhome,
	    "IFS", &vifs,
	    "MAIL", &vmail,
	    "PATH", &vpath,
	    "PS1", &vps1,
	    "PS2", &vps2,
	    NULL, NULL};
	struct intsvals* ivp;

	cp = np;
	while(*cp != '\0')
		if(*cp++ == '=')
			break;
	for(ivp = intsvals; ivp->j_name != NULL; ivp += 1)
		if(vareq(ivp->j_name, np)) {
			*ivp->j_save = cp;
			break;
		}
}

/*
 * Set flags in the shell variable.
 */
VAR* flagvar(char* cp, int f) {
	VAR* vp;

	if((vp = findvar(cp)) == NULL)
		vp = varp = vnode(f, duplstr(cp, 1), varp);
	else if(index(cp, '=') != NULL && (vp = setsvar(cp)) == NULL)
		return (NULL);
	vp->v_flag |= f;
	if(f & VEXP)
		setsexp(vp->v_strp);
	if(f & VSET)
		setsint(vp->v_strp);
	return (vp);
}

int setsexp(char* np) {
	char** envp;

	/* New export values supersede inherited ones */
	for(envp = senvp; envp && *envp; envp += 1)
		if(vareq(np, *envp)) {
			do envp[0] = envp[1];
			while(*envp++ != NULL);
			break;
		}
}

/*
 * See if two variable names are equal.
 */
int vareq(char* cp1, char* cp2) {
	int c2;
	int c1;

	for(;;) {
		if((c1 = *cp1++) == '\0')
			c1 = '=';
		if((c2 = *cp2++) == '\0')
			c2 = '=';
		if(c1 != c2)
			return (0);
		if(c1 == '=')
			return (1);
	}
}

/*
 * Report function for variables.
 */
int tellvar(int f) {
	VAR*   vp;
	char** evp;

	if(f == VEXP)
		for(evp = senvp; evp && *evp;)
			prints("%s\n", *evp++);
	for(vp = varp; vp; vp = vp->v_next)
		if(f == 0 || (vp->v_flag & f))
			prints("%s\n", vp->v_strp);
}

/*
 * Scan the varlist for exportables.
 *  If an exportable matches a variable already in envp, forget it.
 */
char** envlvar(char** envp) {
	char** enpp;
	char** oenvp;
	VAR*   vp;

	for(oenvp = senvp; oenvp && *oenvp; oenvp += 1) {
		for(enpp = envp;; enpp += 1)
			if(*enpp == NULL || vareq(*oenvp, *enpp))
				break;
		if(*enpp == NULL)
			envp = addargl(envp, duplstr(*oenvp, 0));
	}
	for(vp = varp; vp; vp = vp->v_next) {
		if(vp->v_flag & VEXP) {
			for(enpp = envp;; enpp += 1)
				if(*enpp == NULL || vareq(*enpp, vp->v_strp))
					break;
			if(*enpp == NULL)
				envp = addargl(envp, duplstr(vp->v_strp, 0));
		}
	}
	return (envp);
}

VAR* vnode(int f, char* s, VAR* n) {
	VAR* vp;

	vp	   = (VAR*)salloc(sizeof *vp);
	vp->v_flag = f;
	vp->v_strp = s;
	vp->v_next = n;
	return (vp);
}

/* end of sh/var.c */
