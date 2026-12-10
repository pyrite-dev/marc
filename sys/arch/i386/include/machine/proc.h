#ifndef __MACHINE_PROC_H__
#define __MACHINE_PROC_H__

#define MACHINE_HAS_SHARED_LIBS 1

typedef struct proc_context  proc_context_t;
typedef struct vfork_context vfork_context_t;

struct proc_context {
	unsigned int sigsave_pfp;
};

#define VFORK_SAVE_WORDS 16

struct vfork_context {
	unsigned int sp[VFORK_SAVE_WORDS];
};

#endif
