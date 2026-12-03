#ifndef __SYS_WAIT_H__
#define __SYS_WAIT_H__

#include <sys/cdefs.h>
#include <sys/types.h>

/* Wait status encoding: the exit code lives in the high
   byte. There are no signals yet, so a reaped child has
   always exited and WIFSIGNALED is always false. */
#define WIFEXITED(status)   (((status) & 0x7f) == 0)
#define WEXITSTATUS(status) (((status) >> 8) & 0xff)
#define WIFSIGNALED(status) (((status) & 0x7f) != 0)
#define WTERMSIG(status)    ((status) & 0x7f)

__BEGIN_EXTERN_C__

pid_t wait(int* status);
pid_t waitpid(pid_t pid, int* status, int options);

__END_EXTERN_C__

#endif
