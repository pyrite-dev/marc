#ifndef __MACHINE_PROC_H__
#define __MACHINE_PROC_H__

#define MACHINE_HAS_SHARED_LIBS 1

typedef struct proc_context  proc_context_t;
typedef struct vfork_context vfork_context_t;

struct proc_context {
	unsigned int sigsave_pfp;
};

struct vfork_context {
	unsigned int sp[12];
};

#endif
