#ifndef __SYS_PROCINFO_H__
#define __SYS_PROCINFO_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define PROCINFO_RUN	0 /* running or runnable */
#define PROCINFO_SLEEP	1 /* waiting */
#define PROCINFO_STOP	2 /* stopped */
#define PROCINFO_ZOMBIE 3

#define PROCINFO_CMDNAME_MAX 32
#define PROCINFO_TTYNAME_MAX 16
#define PROCINFO_LOGIN_MAX   32

struct procinfo {
	pid_t	      pid;
	pid_t	      ppid;
	pid_t	      pgid;
	pid_t	      sid;
	uid_t	      ruid;
	uid_t	      euid;
	gid_t	      rgid;
	gid_t	      egid;
	int	      state; /* PROCINFO_* */
	int	      nice;
	int	      nthreads;
	dev_t	      tty;			      /* controlling terminal, (dev_t)-1 if none */
	char	      tty_name[PROCINFO_TTYNAME_MAX]; /* "" if none */
	time_t	      start_time;		      /* wall clock at fork, 0 if unknown */
	unsigned long cpu_ticks;		      /* total CPU time, in hz ticks */
	int	      hz;			      /* ticks per second, 0 if unknown */
	unsigned long rss;			      /* resident bytes, approximate */
	unsigned long vsz;			      /* virtual bytes, approximate */
	char	      cmdname[PROCINFO_CMDNAME_MAX];  /* exec basename */
	char	      login[PROCINFO_LOGIN_MAX + 1];
};

__BEGIN_EXTERN_C__

int getprocents(struct procinfo* buf, int max, int* count);

#ifdef __KERNEL__
int sys_getprocents(struct procinfo* buf, int max, int* count);
#endif

__END_EXTERN_C__

#endif
