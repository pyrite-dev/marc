#ifndef __SYS_WAIT_H__
#define __SYS_WAIT_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#define WIFEXITED(status)   (((status) & 0x7f) == 0)
#define WEXITSTATUS(status) (((status) >> 8) & 0xff)
#define WIFSIGNALED(status) (((status) & 0x7f) != 0)
#define WTERMSIG(status)    ((status) & 0x7f)

#define WNOHANG 0x01

struct rusage;

__BEGIN_EXTERN_C__

pid_t wait(int* status);
pid_t waitpid(pid_t pid, int* status, int options);
pid_t wait3(int* status, int options, struct rusage* rusage);
pid_t wait4(pid_t pid, int* status, int options, struct rusage* rusage);

__END_EXTERN_C__

#endif
