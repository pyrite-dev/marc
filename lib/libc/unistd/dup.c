#include <unistd.h>
#include <fcntl.h>

int dup(int oldfd) {
	return fcntl(oldfd, F_DUPFD, 0);
}
