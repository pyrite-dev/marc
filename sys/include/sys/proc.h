#ifndef __SYS_PROC_H__
#define __SYS_PROC_H__

typedef struct proc proc_t;

struct proc;

#include <sys/cdefs.h>
#include <sys/waiter.h>
#include <sys/thread.h>
#include <sys/types.h>

#define PROC_ALIVE  0
#define PROC_ZOMBIE 1

struct proc {
	pid_t	pid;
	proc_t* parent;
	int	state;
	int	status;

	thread_t* thread;

	proc_t* next;

	waiter_t childwait;

	struct file* files[NFILE];
	int	     files_inited;

	void*  image;
	size_t image_size;
	void*  old_image;
	void*  stack;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void proc_init(void);

proc_t* proc_current(void);
proc_t* proc_adopt(void);
proc_t* proc_spawn(void (*entry)(void*), void* arg);
void	proc_exit(int status);

int sys_exit(int status);
int sys_wait(int* status);
int sys_getpid(void);
int sys_exec(const char* path, char* const* argv);

void   _exec_jump(void* frame, void* entry, int argc, char** argv);
void   _exec_start(void* stack, void* top, void* entry, int argc, char** argv);
size_t _exec_trampoline_size(void);
#endif

__END_EXTERN_C__

#endif
