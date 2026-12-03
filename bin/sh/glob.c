/*
 * A shell.
 * Glob interpretation.
 */
#include "sh.h"

#include <sys/types.h>
#include <dirent.h>
#include <sys/stat.h>

#define isdir(s) (((s)->st_mode & S_IFMT) == S_IFDIR)

struct nmlst {
	struct nmlst* g_next;
	char	      g_name[1];
};

char* dirn = NULL;
int   pref = 0;

struct nmlst* newnm(struct nmlst*, char*);
char*	      gany(char*);
char*	      dread(void);
int	      nmcmp(const void*, const void*);
int	      glob2(char*, int, char*);
int	      match(char*, char*);
int	      mksep(char*, int);
void	      newarg(char*, int);
int	      strip(char*);
int	      dopen(char*);

/*
 * Initial glob driver, set up initial directory name, pattern, and
 * suffix; call glob2; sort the results.
 */
int glob1(char* args) {
	char* patt;
	char* suff;
	int   nsep;
	int   myargc;

	if(gany(args) == NULL) {
		/* Nothing to match */
		strip(args);
		newarg(args, 0);
	} else {
		if(dirn != NULL)
			sfree(dirn);
		dirn = salloc(DIRSIZ);
		if(args[0] == '/') {
			pref = 0;
			strcpy(dirn, "/");
			patt = args + 1;
		} else {
			pref = 2;
			strcpy(dirn, "./");
			patt = args;
		}

		if((suff = index(patt, '/')) != NULL)
			for(nsep = 0; *suff == '/'; nsep += 1)
				*suff++ = '\0';
		else
			nsep = 0;
		myargc = nargc;
		glob2(patt, nsep, suff);
		if(myargc != nargc)
			qsort(&nargv[myargc], nargc - myargc,
			      sizeof(nargv[0]), nmcmp);
		else {
			/* No match */
			while(nsep-- > 0)
				*--suff = '/';
			strip(args);
			newarg(args, 0);
		}
	}
}

int nmcmp(const void* cpp1, const void* cpp2) {
	return (strcmp(*(char* const*)cpp1, *(char* const*)cpp2));
}

int glob2(char* patt, int nsep, char* suff) {
	struct nmlst* nmlst = NULL;
	struct nmlst* np;
	char*	      name;
	char *	      nsuff, *ndirn;
	int	      nnsep, dirp;

	if(gany(patt) == NULL) {
		nmlst = newnm(nmlst, patt);
		strip(nmlst->g_name);
	} else if(dopen(dirn) >= 0) {
		while((name = dread()) != NULL) {
			if(match(patt, name) && (name[0] != '.' || patt[0] == '.')) {
				nmlst = newnm(nmlst, name);
			}
		}
	}
	if(nmlst != NULL) {
		ndirn = salloc(strlen(dirn) + DIRSIZ + nsep + 1);
		strcpy(ndirn, dirn);
		sfree(dirn);
		dirn = ndirn;
		dirp = strlen(dirn);
		if((nsuff = suff) != NULL && (nsuff = index(nsuff, '/')) != NULL)
			for(nnsep = 0; *nsuff == '/'; nnsep += 1)
				*nsuff++ = '\0';
		else
			nnsep = 0;
		while(nmlst != NULL) {
			name = dirn + dirp;
			strcpy(name, nmlst->g_name);
			nmlst = (np = nmlst)->g_next;
			sfree((char*)np);
			mksep(name, nsep);
			if(suff != NULL)
				glob2(suff, nnsep, nsuff);
			else
				newarg(dirn + pref, 1);
		}
		while(nnsep-- > 0)
			*--nsuff = '/';
		dirn[dirp] = '\0';
	}
}

/*
 * See if a pattern matches a string.
 * '\' escapes the next character.
 */
int match(char* pp, char* sp) {
	int c2;
	int c1;

	while((c1 = *pp++)) {
		switch(c1) {
		case '?':
			if(*sp++)
				continue;
			return (0);
		case '*':
			do {
				if(match(pp, sp))
					return (1);
			} while(*sp++);
			return (0);
		case '[':
			if((c2 = *sp++) == '\0')
				return (0);
			for(;;) {
				if((c1 = *pp++) == '\0' || c1 == ']')
					return (0);
				if(c1 == '\\' && (c1 = *pp++) == '\0')
					return (0);
				if(c1 == c2)
					break;
				if(*pp == '-') {
					pp += 1;
					if(c2 < c1)
						continue;
					if((c1 = *pp++) == '\0')
						return (0);
					if(c1 == '\\' && (c1 = *pp++) == '\0')
						return (0);
					if(c2 <= c1)
						break;
				}
			}
			while((c1 = *pp++) != ']') {
				if(c1 == '\0')
					return (0);
				if(c1 == '\\' && *pp++ == '\0')
					return (0);
			}
			continue;
		case '\\':
			if((c1 = *pp++) == '\0')
				return (0);
			/* fall through */
		default:
			if(c1 == *sp++)
				continue;
			return (0);
		}
	}
	return (*sp == '\0');
}

struct nmlst* newnm(struct nmlst* olst, char* name) {
	struct nmlst* np;
	int	      n;

	n	   = strlen(name) + 1 + sizeof(*np);
	np	   = (struct nmlst*)salloc(n);
	np->g_next = olst;
	strcpy(np->g_name, name);
	return (np);
}

int mksep(char* cp, int ns) {
	while(*cp != '\0')
		cp += 1;
	while(ns-- > 0)
		*cp++ = '/';
	*cp = '\0';
}

void newarg(char* p, int f) {
	struct stat s;

	if(f && stat(p, &s) < 0)
		return;
	nargc += 1;
	nargv = addargl(nargv, duplstr(p, 0));
}

/*
 * Returns the location of the next unescaped glob character.
 */
char* gany(char* s) {
	int c;

	while(*s)
		if((c = *s++) == '\\')
			if(*s++ == '\0')
				return (NULL);
			else
				continue;
		else if(c == '*' || c == '?' || c == '[')
			return (--s);
	return (NULL);
}

/*
 * get rid of the glob escapes.
 */
int strip(char* s) {
	char* p;

	p = s;
	while(*s)
		if((*p = *s++) == '\\')
			if(*p++ = *s++)
				continue;
			else
				break;
		else
			p++;
	*p = *s;
}

static DIR* dirp	     = NULL;
char	    dtmp[DIRSIZ + 2] = {0};

int dopen(char* p) {
	struct stat s;

	if(dirp) {
		closedir(dirp);
		dirp = NULL;
	}
	if(stat(p, &s) < 0 || !isdir(&s))
		return (-1);
	dirp = opendir(p);
	return (dirp ? 0 : -1);
}

char* dread(void) {
	struct dirent* dp;

	if(dirp == NULL)
		return (NULL);
	while((dp = readdir(dirp)) != NULL) {
		if(dp->d_name[0] == '\0')
			continue;
		strncpy(dtmp, dp->d_name, sizeof dtmp - 1);
		dtmp[sizeof dtmp - 1] = '\0';
		return (dtmp);
	}
	closedir(dirp);
	dirp = NULL;
	return (NULL);
}
