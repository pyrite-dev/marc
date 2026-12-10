#ifndef __MACHINE_PROC_H__
#define __MACHINE_PROC_H__

#define MACHINE_HAS_SHARED_LIBS 0

typedef struct proc_context  proc_context_t;
typedef struct vfork_context vfork_context_t;

struct proc_context {
	unsigned int sigsave_pfp;
	unsigned int sigsave_rip;
	unsigned int sigsave_g0;
};

#define VFORK_MAX_FRAMES 128

struct vfork_context {
	unsigned int n;
	unsigned int frame[VFORK_MAX_FRAMES];
	unsigned int hdr[VFORK_MAX_FRAMES][3];
};

#endif
