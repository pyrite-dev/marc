#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>
#include <sys/types.h>

int execve(const char* path, char* const* argv, char* const* envp) {
	int r;

	(void)envp; /* no environment yet */

	r = _syscall(SYS_exec, (reg_t)path, (reg_t)argv, 0, 0, 0);
	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
