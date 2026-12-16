#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>

#include <sys/syscall.h>
#include <sys/types.h>

char* getcwd(char* buf, size_t size) {
	int r;

	if(buf == NULL) {
		if(size == 0) size = PATH_MAX;
		buf = malloc(size);
		if(buf == NULL) {
			errno = ENOMEM;
			return NULL;
		}
		r = _syscall(SYS_getcwd, (reg_t)buf, (reg_t)size, 0, 0, 0);
		if(r < 0) {
			free(buf);
			errno = -r;
			return NULL;
		}
		return buf;
	}

	if(size == 0) {
		errno = EINVAL;
		return NULL;
	}

	r = _syscall(SYS_getcwd, (reg_t)buf, (reg_t)size, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return NULL;
	}

	return buf;
}
