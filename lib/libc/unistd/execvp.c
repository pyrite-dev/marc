#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <paths.h>

static int execvp_shell(const char* script, char* const* argv) {
	int    argc;
	int    i;
	char** shargv;

	for(argc = 0; argv[argc] != NULL; argc++);

	shargv = malloc((argc + 2) * sizeof(char*));
	if(shargv == NULL) return -1;

	shargv[0] = "sh";
	shargv[1] = (char*)script;
	for(i = 1; i < argc; i++) shargv[i + 1] = argv[i];
	shargv[argc + 1] = NULL;

	execve("/bin/sh", shargv, environ);
	free(shargv);
	return -1;
}

int execvp(const char* file, char* const* argv) {
	char	    buf[PATH_MAX];
	const char* path;
	const char* p;
	const char* end;
	size_t	    len;
	size_t	    filelen;
	int	    eacces;

	if(strchr(file, '/') != NULL) {
		execve(file, argv, environ);
		/* Any file that fails with ENOEXEC is a shell script,
		   slash path or not. */
		if(errno == ENOEXEC) return execvp_shell(file, argv);
		return -1;
	}

	path = getenv("PATH");
	if(path == NULL) path = _PATH_DEFPATH;

	filelen = strlen(file);
	eacces	= 0;

	p = path;
	for(;;) {
		end = p;
		while(*end != '\0' && *end != ':') end++;

		/* Build the candidate path; skip the element if it
		   would not fit in buf. An empty element means the
		   current directory. */
		len = (size_t)(end - p);
		if(len == 0) {
			if(filelen >= sizeof(buf)) goto next;
			strcpy(buf, file);
		} else {
			if(len + 1 + filelen >= sizeof(buf)) goto next;
			memcpy(buf, p, len);
			buf[len] = '/';
			strcpy(buf + len + 1, file);
		}

		execve(buf, argv, environ);
		switch(errno) {
		case EACCES:
			eacces = 1;
			break;
		case ENOENT:
		case ENOTDIR:
			break;
		case ENOEXEC:
			/* A shell script: run it by the full path it
			   was found at, not the bare name. */
			return execvp_shell(buf, argv);
		default:
			return -1;
		}

	next:
		if(*end == '\0') break;
		p = end + 1;
	}

	if(eacces) errno = EACCES;
	else
		errno = ENOENT;
	return -1;
}
