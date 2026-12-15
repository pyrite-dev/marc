#include <syslog.h>
#include <sys/socket.h>
#include <sys/un.h>

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char* log_ident = "syslog";
static int	   log_opt;
static int	   log_facility = LOG_USER;
static int	   log_mask	= 0xff;
static int	   log_fd	= -1;

void _syslog_open(const char* ident, int logopt, int facility) {
	if(ident != NULL) log_ident = ident;
	log_opt = logopt;
	if(facility != 0) log_facility = facility;
}

void _syslog_close(void) {
	if(log_fd >= 0) close(log_fd);
	log_fd	  = -1;
	log_ident = "syslog";
	log_opt	  = 0;
}

int setlogmask(int mask) {
	int old = log_mask;

	if(mask != 0) log_mask = mask;
	return old;
}

static int log_connect(void) {
	struct sockaddr_un sun;
	int		   fd;

	if(log_fd >= 0) return log_fd;
	fd = socket(AF_UNIX, SOCK_DGRAM, 0);
	if(fd < 0) return -1;
	memset(&sun, 0, sizeof(sun));
	sun.sun_family = AF_UNIX;
	strcpy(sun.sun_path, "/dev/log");
	if(connect(fd, (struct sockaddr*)&sun, sizeof(sun)) < 0) {
		close(fd);
		return -1;
	}
	log_fd = fd;
	return fd;
}

void vsyslog(int priority, const char* message, va_list ap) {
	char	buf[1024];
	char	msg[768];
	int	pri	    = priority & 0x07;
	int	fac	    = priority & ~0x07;
	int	saved_errno = errno;
	int	n, fd;
	va_list aq;

	if(!(log_mask & (1 << pri))) return;
	if(fac == 0) fac = log_facility;

	/* expand %m as BSD does */
	{
		const char* fmt = message;
		char	    fmt2[512];
		size_t	    o = 0;
		size_t	    i;

		for(i = 0; fmt[i] != '\0' && o + 1 < sizeof(fmt2); i++) {
			if(fmt[i] == '%' && fmt[i + 1] == 'm') {
				const char* e = strerror(saved_errno);
				size_t	    l = strlen(e);

				if(o + l >= sizeof(fmt2)) l = sizeof(fmt2) - o - 1;
				memcpy(fmt2 + o, e, l);
				o += l;
				i++;
			} else {
				fmt2[o++] = fmt[i];
			}
		}
		fmt2[o] = '\0';
		va_copy(aq, ap);
		vsnprintf(msg, sizeof(msg), fmt2, aq);
		va_end(aq);
	}

	if(log_opt & LOG_PID) {
		n = snprintf(buf, sizeof(buf), "<%d>%s[%d]: %s", fac | pri, log_ident, (int)getpid(), msg);
	} else {
		n = snprintf(buf, sizeof(buf), "<%d>%s: %s", fac | pri, log_ident, msg);
	}
	if(n < 0) return;
	if(n >= (int)sizeof(buf)) n = sizeof(buf) - 1;

	if(log_opt & LOG_PERROR) {
		write(2, buf, (size_t)n);
		write(2, "\n", 1);
	}

	fd = log_connect();
	if(fd >= 0 && send(fd, buf, (size_t)n, 0) >= 0) {
		errno = saved_errno;
		return;
	}
	if(log_fd >= 0) {
		close(log_fd);
		log_fd = -1;
	}

	/* no syslogd: append to /var/log/messages */
	fd = open("/var/log/messages", O_WRONLY | O_CREAT | O_APPEND, 0644);
	if(fd >= 0) {
		write(fd, buf, (size_t)n);
		write(fd, "\n", 1);
		close(fd);
	} else if(log_opt & LOG_CONS) {
		fd = open("/dev/console", O_WRONLY);
		if(fd >= 0) {
			write(fd, buf, (size_t)n);
			write(fd, "\n", 1);
			close(fd);
		}
	}
	errno = saved_errno;
}

void syslog(int priority, const char* message, ...) {
	va_list ap;

	va_start(ap, message);
	vsyslog(priority, message, ap);
	va_end(ap);
}
