#ifndef __SYS_PROC_H__
#define __SYS_PROC_H__

typedef struct proc	 proc_t;
typedef struct hchunk	 hchunk_t;
typedef struct swapgroup swapgroup_t;
typedef struct swapblock swapblock_t;
typedef struct memblock	 memblock_t;

#include <sys/cdefs.h>
#include <sys/waiter.h>
#include <sys/thread.h>
#include <sys/types.h>
#include <sys/param.h>
#include <sys/resource.h>
#include <machine/regs.h>
#include <machine/proc.h>
#include <machine/pmap.h>
#include <sys/vm.h>
#include <sys/procinfo.h>

#include <signal.h>

#include <limits.h>

#define PROC_ALIVE   0
#define PROC_ZOMBIE  1
#define PROC_STOPPED 2

#define SWAP_RESIDENT	  0 /* home contents are current */
#define SWAP_SWAPPING_OUT 1
#define SWAP_SWAPPED	  2 /* contents in arena and/or swap extents */
#define SWAP_SWAPPING_IN  3

struct file;
struct rusage;

struct proc {
	pid_t	pid;
	pid_t	pgid;
	pid_t	sid;
	int	nice;
	dev_t	ctty;
	int	ctty_acquired;
	char	login_name[MAXLOGNAME + 1];
	proc_t* parent;
	int	state;
	int	status;
	int	stopsig;
	int	stop_reported;

	thread_t* thread;
	thread_t* threads;

	proc_t* next;

	waiter_t childwait;
	waiter_t vforkwait;
	waiter_t stopwait;
	waiter_t sigwait;
	int	 vfork;

	vfork_context_t	 vfork_ctx;
	thread_context_t vfork_thread_ctx;

	struct file*  files[NFILE];
	unsigned char fd_flags[NFILE];
	int	      files_inited;

	void*  image;
	size_t image_size;
	void*  brk;
	void*  brk_base;
	void*  brk_max;
	pmap_t pmap;

	hchunk_t*	hchunks;
	struct vmspace* vmspace;
	void*		old_image;
	void*		stack;

	swapgroup_t*  group;
	memblock_t*   memblocks;
	memblock_t*   image_mb;
	int	      swap_state;
	int	      swap_pinned;
	int	      swap_ref;
	unsigned long swap_last_run;

	mode_t umask;

	uid_t	      ruid;
	uid_t	      euid;
	uid_t	      suid;
	gid_t	      rgid;
	gid_t	      egid;
	gid_t	      sgid;
	int	      ngroups;
	gid_t	      groups[NGROUPS_MAX];
	struct rlimit rlimit[RLIM_NLIMITS];
	char	      cwd[128];
	char	      root[128];
	sig_t	      sighand[NSIG];
	unsigned int  sig_pending;
	sigset_t      sig_mask;
	sigset_t      sighand_mask[NSIG];
	int	      sighand_flags[NSIG];
	sigset_t      sigsave_mask;
	sigset_t      sigsusp_mask;
	int	      sigsusp;

	int sigdeath;
	int sig_active;

	unsigned long alarm_deadline;
	int	      alarm_armed;

	proc_context_t ctx;

	unsigned long uticks;
	unsigned long child_ticks;

	time_t start_time;
	char   cmdname[PROCINFO_CMDNAME_MAX];
};

struct hchunk {
	hchunk_t* next;
	void*	  base;
	size_t	  size;
	size_t	  pad;
};

struct swapblock {
	swapblock_t* next;
	void*	     home;
	size_t	     size;
	int	     refs;
	int	     borrowed; /* home owned by a slot, not freed here */
};

struct swap_backend;

struct memblock {
	memblock_t*	     next;
	swapblock_t*	     block;
	void*		     arena;
	struct swap_backend* swap_be;
	long		     swap_off; /* -1: no extent */
	int		     swap_tmp;
};

struct swapgroup {
	swapblock_t* blocks;
	int	     members;
	proc_t*	     resident;
	int	     dissolve_pending;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
void proc_init(void);

proc_t* proc_current(void);
int	proc_alive(pid_t pid);
proc_t* proc_adopt(void);
proc_t* proc_spawn(void (*entry)(void*), void* arg);
void	proc_exit(int status);

int  sys_exit(int status);
int  sys_fork(struct iregs* iregs);
int  sys_vfork(struct iregs* iregs);
int  proc_swap_to(proc_t* proc);
void proc_group_leave(proc_t* proc);
void proc_vfork_done(proc_t* proc);

void _vfork_context(thread_context_t* ctx, struct iregs* iregs, unsigned int retval);
void _vfork_save(vfork_context_t* ctx, struct iregs* iregs);
void _vfork_restore(vfork_context_t* ctx, thread_context_t* thread_ctx);
int  sys_brk(void* addr);
int  sys_halloc(int size);
int  sys_hfree(void* ptr);
struct mmap_seg;
int	      sys_mmap(int fd, size_t span, const struct mmap_seg* segs, int nsegs);
int	      sys_munmap(void* ptr);
void*	      proc_hchunk_alloc(proc_t* proc, size_t size);
void	      proc_hchunk_free_all(proc_t* proc);
int	      sys_wait(int* status);
int	      sys_waitpid(pid_t pid, int* status, int options);
int	      sys_wait3(int* status, int options, struct rusage* rusage);
int	      sys_wait4(pid_t pid, int* status, int options, struct rusage* rusage);
int	      sys_exit_group(int status);
int	      sys_clone(struct iregs* iregs, unsigned long flags, void* stack, int* parent_tid, int* child_tid, unsigned long tls);
int	      sys_futex(volatile int* uaddr, int op, int val, const struct timespec* timeout, int* uaddr2, int val3);
int	      sys_atomic(volatile int* uaddr, int op, int val, int val2);
int	      sys_set_thread_area(unsigned int base);
int	      sys_get_thread_area(void);
void	      futex_wake_user(unsigned int addr, int count);
int	      sys_getpid(void);
int	      sys_getuid(void);
int	      sys_geteuid(void);
int	      sys_getgid(void);
int	      sys_getegid(void);
int	      sys_getppid(void);
int	      sys_setuid(uid_t uid);
int	      sys_setgid(gid_t gid);
int	      sys_seteuid(uid_t uid);
int	      sys_setegid(gid_t gid);
int	      sys_getgroups(int size, gid_t* list);
int	      sys_setgroups(int size, const gid_t* list);
int	      sys_exec(const char* path, char* const* argv, char* const* envp);
int	      sys_signal(int sig, sig_t handler);
int	      sys_sigaction(int sig, const struct sigaction* act, struct sigaction* oact);
int	      sys_sigprocmask(int how, const sigset_t* set, sigset_t* oset);
int	      sys_sigpending(sigset_t* set);
int	      sys_sigsuspend(const sigset_t* set);
int	      sys_sleep(unsigned int seconds);
int	      sys_setpgid(pid_t pid, pid_t pgid);
int	      sys_getpgid(pid_t pid);
int	      sys_getrlimit(int resource, struct rlimit* rlp);
int	      sys_setrlimit(int resource, const struct rlimit* rlp);
int	      sys_getrusage(int who, struct rusage* rusage);
unsigned long sched_proc_ticks(proc_t* proc);
int	      sys_getpriority(int which, id_t who);
int	      sys_setpriority(int which, id_t who, int prio);
int	      sys_setsid(void);
int	      sys_setlogin(const char* name);
int	      sys_getlogin(char* buf, size_t size);
int	      sys_alarm(unsigned int seconds);
void	      proc_alarm_check(void);
int	      proc_ctty_held(dev_t dev, proc_t* self);
int	      sys_sigreturn(struct iregs* iregs);
void	      signal_deliver(struct iregs* iregs);
int	      signal_pending_eintr(proc_t* proc);
int	      signal_pending_eintr_except(proc_t* proc, int except);
void	      proc_post_signal(proc_t* proc, int sig);
void	      proc_post_signal_group(pid_t pgid, int sig);
int	      _signal_deliver(struct iregs* iregs, int sig, sig_t handler);
int	      _signal_return(struct iregs* iregs);
int	      sys_kill(pid_t pid, int sig);
int	      sys_umask(mode_t mask);
#endif

__END_EXTERN_C__

#endif
