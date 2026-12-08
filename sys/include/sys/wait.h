#ifndef __SYS_WAIT_H__
#define __SYS_WAIT_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define _W_INT(w) (*(int *)&(w)) 

#define WIFEXITED(status)   ((_W_INT(status) & 0x7f) == 0)
#define WEXITSTATUS(status) ((_W_INT(status) >> 8) & 0xff)
#define WIFSIGNALED(status) ((_W_INT(status) & 0x7f) != 0 && (_W_INT(status) & 0x7f) != 0x7f)
#define WTERMSIG(status)    (_W_INT(status) & 0x7f)
#define WIFSTOPPED(status)  ((_W_INT(status) & 0xff) == 0x7f)
#define WSTOPSIG(status)    ((_W_INT(status) >> 8) & 0xff)

#define WNOHANG	  0x01
#define WUNTRACED 0x02

union wait {
        int     w_status;
        struct {
#ifdef __LITTLE_ENDIAN__
                unsigned int    w_Termsig:7,
                                w_Coredump:1,
                                w_Retcode:8,
                                w_Filler:16;
#else
                unsigned int    w_Filler:16,
                                w_Retcode:8,
                                w_Coredump:1,
                                w_Termsig:7;
#endif
        } w_T;
        struct {
#ifdef __LITTLE_ENDIAN__
                unsigned int    w_Stopval:8,
                                w_Stopsig:8,
                                w_Filler:16;
#else
                unsigned int    w_Filler:16,
                                w_Stopsig:8,
                                w_Stopval:8;
#endif
        } w_S;
};
#define w_termsig       w_T.w_Termsig
#define w_coredump      w_T.w_Coredump
#define w_retcode       w_T.w_Retcode
#define w_stopval       w_S.w_Stopval
#define w_stopsig       w_S.w_Stopsig

struct rusage;

__BEGIN_EXTERN_C__

pid_t wait(int* status);
pid_t waitpid(pid_t pid, int* status, int options);
pid_t wait3(int* status, int options, struct rusage* rusage);
pid_t wait4(pid_t pid, int* status, int options, struct rusage* rusage);

__END_EXTERN_C__

#endif
