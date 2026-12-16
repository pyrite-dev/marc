#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>

static int ttyname_scan(const char* dirname, dev_t rdev, char* path, size_t path_size) {
	struct stat    est;
	DIR*	       dir;
	struct dirent* ent;
	int	       found;

	dir = opendir(dirname);
	if(dir == NULL) return 0;

	found = 0;
	while((ent = readdir(dir)) != NULL) {
		if(strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0 || strcmp(ent->d_name, "tty") == 0) continue;

		snprintf(path, path_size, "%s/%s", dirname, ent->d_name);

		if(stat(path, &est) != 0) continue;
		if(!S_ISCHR(est.st_mode)) continue;
		if(est.st_rdev != rdev) continue;

		found = 1;
		break;
	}

	closedir(dir);

	return found;
}

int ttyname_r(int fd, char* buf, size_t size) {
	struct stat st;
	char	    path[64];
	int	    found;

	if(!isatty(fd)) return ENOTTY;
	if(fstat(fd, &st) != 0) return errno;

	/* /dev first: a legacy pair keeps its ttypN name */
	found = ttyname_scan("/dev", st.st_rdev, path, sizeof(path));
	if(!found) found = ttyname_scan("/dev/pts", st.st_rdev, path, sizeof(path));

	if(!found) return ENODEV;
	if(strlen(path) + 1 > size) return ERANGE;

	strcpy(buf, path);

	return 0;
}

char* ttyname(int fd) {
	static char buf[64];
	int	    error;

	error = ttyname_r(fd, buf, sizeof(buf));
	if(error != 0) {
		errno = error;
		return NULL;
	}

	return buf;
}
