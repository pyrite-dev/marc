#ifndef __SIGNAL_H__
#define __SIGNAL_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/signal.h>

__BEGIN_EXTERN_C__

extern const char* const sys_siglist[];
extern const char* const sys_signame[];

sig_t signal(int sig, sig_t handler);
int   kill(pid_t pid, int sig);
int   raise(int sig);
int   killpg(pid_t pgrp, int sig);

int sigaction(int sig, const struct sigaction* act, struct sigaction* oact);
int sigprocmask(int how, const sigset_t* set, sigset_t* oset);
int sigpending(sigset_t* set);
int sigsuspend(const sigset_t* set);

int sigemptyset(sigset_t* set);
int sigfillset(sigset_t* set);
int sigaddset(sigset_t* set, int sig);
int sigdelset(sigset_t* set, int sig);
int sigismember(const sigset_t* set, int sig);

struct sigvec {
	sig_t sv_handler;
	int   sv_mask;
	int   sv_flags;
};

#define SV_ONSTACK   0x0001
#define SV_INTERRUPT 0x0002
#define SV_RESETHAND 0x0004

int sigvec(int sig, struct sigvec* vec, struct sigvec* ovec);
int sigblock(int mask);
int siginterrupt(int sig, int flag);
int sigpause(int mask);
int sigsetmask(int mask);

__END_EXTERN_C__

#endif
