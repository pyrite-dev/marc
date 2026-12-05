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

__END_EXTERN_C__

#endif
