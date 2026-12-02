#ifndef __SYS_WAIT_H__
#define __SYS_WAIT_H__

#include <sys/cdefs.h>
#include <sys/types.h>

__BEGIN_EXTERN_C__

pid_t wait(int* status);
pid_t waitpid(pid_t pid, int* status, int options);

__END_EXTERN_C__

#endif
