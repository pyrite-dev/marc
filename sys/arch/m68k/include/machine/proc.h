#ifndef __MACHINE_PROC_H__
#define __MACHINE_PROC_H__

typedef struct vfork_context vfork_context_t;

struct vfork_context {
	unsigned int sp[12];
};

#endif
