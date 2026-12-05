#include <errno.h>
#include <unistd.h>

/* TODO: symlink */

int symlink(const char* target, const char* link) {
	errno = ENOSYS;
	return -1;
}
