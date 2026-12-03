#include <unistd.h>
#include <errno.h>

#include <sys/syscall.h>

void* _halloc(long size) {
	int r = _syscall(SYS_halloc, (reg_t)size, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return NULL;
	}

	return (void*)r;
}
