#include <fcntl.h>

#include <sys/types.h>

int creat(const char* pathname, mode_t mode) {
	return open(pathname, O_WRONLY | O_CREAT | O_TRUNC, mode);
}
