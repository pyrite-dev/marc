#include <util.h>

#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/uio.h>
#include <unistd.h>

static jmp_buf ttymsg_env;

static void ttymsg_alarm(int signo) {
	longjmp(ttymsg_env, 1);
}

char* ttymsg(struct iovec* iov, int iovcnt, char* line, int timeout) {
	static char buf[128];
	char	    path[64];
	sig_t	    ohandler;
	int	    fd;

	if(line[0] == '/') {
		snprintf(path, sizeof(path), "%s", line);
	} else {
		snprintf(path, sizeof(path), "/dev/%s", line);
	}

	fd = open(path, O_WRONLY);
	if(fd < 0) {
		snprintf(buf, sizeof(buf), "%s: %s", path, strerror(errno));
		return buf;
	}

	ohandler = signal(SIGALRM, ttymsg_alarm);
	if(setjmp(ttymsg_env) != 0) {
		alarm(0);
		signal(SIGALRM, ohandler);
		close(fd);
		snprintf(buf, sizeof(buf), "%s: timeout", path);
		return buf;
	}

	alarm(timeout);
	if(writev(fd, iov, iovcnt) < 0) {
		snprintf(buf, sizeof(buf), "%s: %s", path, strerror(errno));
		alarm(0);
		signal(SIGALRM, ohandler);
		close(fd);
		return buf;
	}
	alarm(0);
	signal(SIGALRM, ohandler);
	close(fd);

	return NULL;
}
