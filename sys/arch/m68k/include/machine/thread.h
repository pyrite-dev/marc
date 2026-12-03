#ifndef __MACHINE_THREAD_H__
#define __MACHINE_THREAD_H__

#include <machine/regs.h>

typedef struct iregs	     thread_context_t;
typedef struct iregs	     thread_intr_context_t;
typedef struct vfork_context vfork_ctx_t;

struct vfork_context {
	unsigned int sp[12];
};

#endif
