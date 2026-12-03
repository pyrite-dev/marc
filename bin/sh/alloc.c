/* sh/alloc.c */

#include "sh.h"

/*
 * Externals.
 */
BUF*  bufap  = NULL;   /* Head of allocation list */
BUF*  buffp  = NULL;   /* Tail of free list */
BUF** bufapp = &bufap; /* Tail of allocation list */

/*
 * Given a string, return a pointer to a copy of it.  If 'f'
 * is set, don't add it onto the free list.
 */
char* duplstr(char* cp0, int f) {
	char *cp1, *cp2;

	cp1 = cp0;
	while(*cp1++);
	cp2 = f ? salloc(cp1 - cp0) : balloc(cp1 - cp0);
	cp1 = cp2;
	while(*cp1++ = *cp0++);
	return (cp2);
}

/*
 * Create an argument list.
 */
char** makargl(void) {
	char** app;

	app = (char**)balloc((1 + IALSIZE) * sizeof(char*));
	app++;
	app[-1] = (char*)(size_t)IALSIZE;
	app[0]	= NULL;
	return (app);
}

/*
 * Add an element to an argument list.
 */
char** addargl(char** app, char* sp) {
	char**	 napp;
	char**	 rapp;
	unsigned n, i;

	rapp = app;
	n    = (size_t)rapp[-1];
	while(*rapp++ != NULL);
	if(rapp - app >= n) {
		napp = (char**)balloc((1 + n * 2) * sizeof(char*));
		napp++;
		napp[-1] = (char*)(size_t)(n * 2);
		for(i = 0; i < n; i++)
			napp[i] = app[i];
		napp[n - 1] = sp;
		napp[n]	    = NULL;
		return (napp);
	}
	*rapp	= NULL;
	*--rapp = sp;
	return (app);
}

/*
 * Save allocation position.
 */
BUF** savebuf(void) {
	return (bufapp);
}

/*
 * Free everything allocated since passed allocation position
 * was saved.
 */
int freebuf(BUF** bpp) {
	*bufapp = buffp;
	buffp	= *bpp;
	*bpp	= NULL;
	bufapp	= bpp;
}

/*
 * Allocate a buffer 'n' bytes long.
 * Add it onto the allocated buffer list.
 */
char* balloc(int n) {
	BUF *bp, **bpp;

	bpp = &buffp;
	for(;;) {
		if((bp = *bpp) == NULL) {
			bp	   = (BUF*)salloc(sizeof(BUF) + n);
			bp->b_size = n;
			break;
		}
		if(bp->b_size == n) {
			*bpp = bp->b_next;
			break;
		}
		bpp = &bp->b_next;
	}
	*bufapp = bp;
	bufapp	= &bp->b_next;
	*bufapp = NULL;
	return ((char*)bp + sizeof(BUF));
}

/*
 * Allocate 'n' bytes.
 */
char* salloc(int n) {
	char* cp;

	if((cp = malloc(n)) == NULL) {
		prints("Out of memory\n");
		reset(RNOSBRK);
		NOTREACHED;
	}
	return (cp);
}

/*
 * Free something allocated by 'salloc'.
 */
void sfree(char* cp) {
	free(cp);
}

/*
 * Deallocate a vector.
 */
void vfree(char** vecp) {
	char** vpp;

	if(vecp == NULL)
		return;
	for(vpp = vecp; *vpp != NULL; vpp += 1)
		sfree(*vpp);
	sfree((char*)vecp);
}

char** vdupl(char** vecp) {
	char **vp, **nvp, **tvp;

	for(vp = vecp; *vp++ != NULL;);
	tvp = nvp = (char**)salloc((vp - vecp) * sizeof *vp);
	for(vp = vecp; *vp != NULL;)
		*tvp++ = duplstr(*vp++, 1);
	*tvp = NULL;
	return (nvp);
}

/* end of sh/alloc.c */
