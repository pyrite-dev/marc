#include <unistd.h>
#include <errno.h>
#include <fcntl.h>

#include <sys/syscall.h>
#include <sys/types.h>

int ftruncate(int fd, off_t length) {
	int r = _syscall(SYS_ftruncate, (reg_t)fd, (reg_t)length, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}

int truncate(const char* path, off_t length) {
	int fd;
	int error;

	if(path == NULL) {
		errno = EFAULT;
		return -1;
	}

	fd = open(path, O_WRONLY);
	if(fd < 0) return -1;

	if(ftruncate(fd, length) != 0) {
		error = errno;
		close(fd);
		errno = error;
		return -1;
	}

	close(fd);
	return 0;
}
