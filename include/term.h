#ifndef __TERM_H__
#define __TERM_H__

#include <sys/cdefs.h>

__BEGIN_EXTERN_C__

int   tgetent(char* bp, char* name);
int   tgetnum(char* id);
int   tgetflag(char* id);
char* tgetstr(char* id, char** area);
char* tgoto(char* CM, int destcol, int destline);
int   tputs(char* cp, int affcnt, void (*outc)(int c));

__END_EXTERN_C__

#endif
