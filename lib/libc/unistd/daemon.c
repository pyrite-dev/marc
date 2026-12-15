#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

int daemon(int nochdir, int noclose) {
	pid_t pid;
	int   fd;

	pid = fork();
	if(pid < 0) return -1;
	if(pid > 0) _exit(0);
	if(setsid() < 0) return -1;
	if(!nochdir) chdir("/");
	if(!noclose) {
		fd = open("/dev/null", O_RDWR);
		if(fd >= 0) {
			dup2(fd, 0);
			dup2(fd, 1);
			dup2(fd, 2);
			if(fd > 2) close(fd);
		}
	}
	return 0;
}
