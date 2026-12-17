#ifndef __SYS_SIGNAL_H__
#define __SYS_SIGNAL_H__

#define SIGHUP	  1
#define SIGINT	  2
#define SIGQUIT	  3
#define SIGILL	  4
#define SIGTRAP	  5
#define SIGABRT	  6
#define SIGEMT	  7
#define SIGFPE	  8
#define SIGKILL	  9
#define SIGBUS	  10
#define SIGSEGV	  11
#define SIGSYS	  12
#define SIGPIPE	  13
#define SIGALRM	  14
#define SIGTERM	  15
#define SIGURG	  16
#define SIGSTOP	  17
#define SIGTSTP	  18
#define SIGCONT	  19
#define SIGCHLD	  20
#define SIGTTIN	  21
#define SIGTTOU	  22
#define SIGIO	  23
#define SIGXCPU	  24
#define SIGXFSZ	  25
#define SIGVTALRM 26
#define SIGPROF	  27
#define SIGWINCH  28
#define SIGUSR1	  30
#define SIGUSR2	  31

#define NSIG 32

typedef int sig_atomic_t;
typedef void (*sig_t)(int);

#define SIG_DFL (sig_t)0
#define SIG_IGN (sig_t)1
#define SIG_ERR (sig_t) - 1

typedef unsigned int sigset_t;

struct sigaction {
	sig_t	 sa_handler;
	sigset_t sa_mask;
	int	 sa_flags;
};

#define SA_RESTART   0x1
#define SA_NODEFER   0x2
#define SA_RESETHAND 0x4

#define SIG_BLOCK   0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2

#define sigmask(m) (1 << ((m) - 1))

#endif
