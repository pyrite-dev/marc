/*
 * Definitions etc. for regexp(3) routines.
 *
 * Caveat:  this is V8 regexp(3) [actually, a reimplementation thereof],
 * not the System V one.
 */
#ifndef __REGEXP_H__
#define __REGEXP_H__

#include <sys/cdefs.h>

#define NSUBEXP 10
typedef struct regexp {
	char* startp[NSUBEXP];
	char* endp[NSUBEXP];
	char  regstart;	  /* Internal use only. */
	char  reganch;	  /* Internal use only. */
	char* regmust;	  /* Internal use only. */
	int   regmlen;	  /* Internal use only. */
	char  program[1]; /* Unwarranted chumminess with compiler. */
} regexp;

__BEGIN_EXTERN_C__

#define regcomp	 compat_regcomp
#define regexec	 execat_regexec
#define regsub	 subat_regsub
#define regerror errorat_regerror

regexp* regcomp(const char* pat);
int	regexec(const regexp* re, const char* str);
void	regsub(const regexp* re, const char* src, char* dst);
void	regerror(const char* msg);

__END_EXTERN_C__

#endif
