#include <errno.h>
#include <unistd.h>

int vhangup(void) {
	errno = ENOSYS;

	return -1;
}
