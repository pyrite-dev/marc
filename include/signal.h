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

int sigblock(int mask);
int siginterrupt(int sig, int flag);
int sigpause(int mask);
int sigsetmask(int mask);

__END_EXTERN_C__

#endif
