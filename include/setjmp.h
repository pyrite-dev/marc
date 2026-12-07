#ifndef __SETJMP_H__
#define __SETJMP_H__

#include <sys/cdefs.h>
#include <machine/setjmp.h>

__BEGIN_EXTERN_C__

int  setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val);
int  _setjmp(jmp_buf env);
void _longjmp(jmp_buf env, int val);

__END_EXTERN_C__

#endif
