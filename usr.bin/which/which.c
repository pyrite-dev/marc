#include <limits.h>
#include <paths.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int aflag;
static int sflag;

static void usage(void);
static int  executable(const char* path);
static int  find(const char* name, const char* path);

int main(int argc, char** argv) {
	const char* path;
	int	    ch, i, status;

	while((ch = getopt(argc, argv, "as")) != EOF)
		switch(ch) {
		case 'a':
			aflag = 1;
			break;
		case 's':
			sflag = 1;
			break;
		case '?':
		default:
			usage();
		}
	argc -= optind;
	argv += optind;
	if(argc == 0) usage();

	path = getenv("PATH");
	if(path == NULL) path = _PATH_DEFPATH;

	status = 0;
	for(i = 0; i < argc; i++)
		if(!find(argv[i], path)) {
			if(!sflag) fprintf(stderr, "%s: Command not found.\n", argv[i]);
			status = 1;
		}
	return status;
}

static int executable(const char* path) {
	struct stat st;

	if(stat(path, &st) < 0 || S_ISDIR(st.st_mode)) return 0;
	return access(path, X_OK) == 0;
}

static int find(const char* name, const char* path) {
	char	    buf[PATH_MAX];
	const char* p;
	size_t	    dlen, nlen;
	int	    found;

	if(strchr(name, '/') != NULL) {
		if(!executable(name)) return 0;
		if(!sflag) printf("%s\n", name);
		return 1;
	}

	nlen  = strlen(name);
	found = 0;
	p     = path;
	for(;;) {
		const char* colon = strchr(p, ':');
		const char* dir	  = p;

		dlen = colon != NULL ? (size_t)(colon - p) : strlen(p);
		if(dlen == 0) {
			dir  = ".";
			dlen = 1;
		}
		if(dlen + 1 + nlen + 1 <= sizeof(buf)) {
			memcpy(buf, dir, dlen);
			buf[dlen] = '/';
			memcpy(buf + dlen + 1, name, nlen + 1);
			if(executable(buf)) {
				if(!sflag) printf("%s\n", buf);
				found = 1;
				if(!aflag) return 1;
			}
		}
		if(colon == NULL) break;
		p = colon + 1;
	}
	return found;
}

static void usage(void) {
	fprintf(stderr, "usage: which [-as] name ...\n");
	exit(1);
}
