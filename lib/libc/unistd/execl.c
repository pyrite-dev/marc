#include <errno.h>
#include <stdarg.h>
#include <unistd.h>

#define EXECL_MAXARGS 32

int execl(const char* path, const char* arg, ...) {
	va_list ap;
	char*	argv[EXECL_MAXARGS];
	int	n;

	argv[0] = (char*)arg;
	va_start(ap, arg);
	for(n = 1; n < EXECL_MAXARGS; n++) {
		argv[n] = va_arg(ap, char*);
		if(argv[n] == NULL) break;
	}
	va_end(ap);
	if(n == EXECL_MAXARGS) {
		errno = E2BIG;
		return -1;
	}

	return execve(path, argv, environ);
}

int execle(const char* path, const char* arg, ...) {
	va_list ap;
	char*	argv[EXECL_MAXARGS];
	int	n;
	char**	env;

	argv[0] = (char*)arg;
	va_start(ap, arg);
	for(n = 1; n < EXECL_MAXARGS; n++) {
		argv[n] = va_arg(ap, char*);
		if(argv[n] == NULL) break;
	}
	if(n != EXECL_MAXARGS) env = va_arg(ap, char**);
	va_end(ap);
	if(n == EXECL_MAXARGS) {
		errno = E2BIG;
		return -1;
	}

	return execve(path, argv, env);
}

int execlp(const char* file, const char* arg, ...) {
	va_list ap;
	char*	argv[EXECL_MAXARGS];
	int	n;

	argv[0] = (char*)arg;
	va_start(ap, arg);
	for(n = 1; n < EXECL_MAXARGS; n++) {
		argv[n] = va_arg(ap, char*);
		if(argv[n] == NULL) break;
	}
	va_end(ap);
	if(n == EXECL_MAXARGS) {
		errno = E2BIG;
		return -1;
	}

	return execvp(file, argv);
}
