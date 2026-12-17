#ifndef __MACHINE_THREAD_H__
#define __MACHINE_THREAD_H__

#include <machine/regs.h>

typedef struct iregs thread_context_t;

struct thread;

int  _thread_fpu_alloc(struct thread* thread);
int  _thread_fpu_inherit(struct thread* dst, struct thread* src);
void _thread_fpu_reset(struct thread* thread);
void _thread_fpu_free(struct thread* thread);
void _thread_fpu_save(struct thread* thread);
void _thread_fpu_restore(struct thread* thread);

#endif
